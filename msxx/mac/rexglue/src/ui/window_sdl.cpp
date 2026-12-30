// SPDX-License-Identifier: GPL-3.0-only
// See window_sdl.h
#include <rex/ui/window_sdl.h>

#include <algorithm>
#include <atomic>
#include <functional>
#include <memory>
#include <string>

#include <SDL3/SDL.h>
#include <SDL3/SDL_metal.h>

#include <rex/cvar.h>
#include <rex/graphics/flags.h>
#include <rex/graphics/video_mode_util.h>
#include <rex/logging.h>
#include <rex/ui/flags.h>
#include <rex/ui/menu_item.h>
#include <rex/ui/surface_mac.h>
#include <rex/ui/virtual_key.h>

namespace rex::ui {

namespace {

// The size that the settings ask for, else the one the game wants
uint32_t Resolve(int32_t window, const char* window_name, int32_t mode, const char* mode_name, bool height, uint32_t requested) {
  if (window > 0) return uint32_t(window);
  if (rex::cvar::HasNonDefaultValue(window_name)) return requested;
  if (rex::cvar::HasNonDefaultValue(mode_name) && mode > 0) return uint32_t(std::clamp(mode, 1, 8192));
  int32_t w = 0, h = 0;
  if (rex::graphics::video_mode_util::TryGetResolutionPresetFromCVar(w, h)) return uint32_t(std::clamp(height ? h : w, 1, 8192));
  return requested;
}

VirtualKey FromSDL(SDL_Keycode key) {
  using V = VirtualKey;
  if (key >= SDLK_A && key <= SDLK_Z) return V(uint16_t(V::kA) + uint16_t(key - SDLK_A));
  if (key >= SDLK_0 && key <= SDLK_9) return V(uint16_t(V::k0) + uint16_t(key - SDLK_0));
  if (key >= SDLK_F1 && key <= SDLK_F12) return V(uint16_t(V::kF1) + uint16_t(key - SDLK_F1));
  if (key >= SDLK_F13 && key <= SDLK_F24) return V(uint16_t(V::kF13) + uint16_t(key - SDLK_F13));
  if (key >= SDLK_KP_1 && key <= SDLK_KP_9) return V(uint16_t(V::kNumpad1) + uint16_t(key - SDLK_KP_1));
  switch (key) {
    case SDLK_KP_0: return V::kNumpad0;
    case SDLK_KP_PLUS: return V::kAdd;
    case SDLK_KP_MINUS: return V::kSubtract;
    case SDLK_KP_MULTIPLY: return V::kMultiply;
    case SDLK_KP_DIVIDE: return V::kDivide;
    case SDLK_KP_PERIOD: return V::kDecimal;
    case SDLK_ESCAPE: return V::kEscape;
    case SDLK_RETURN:
    case SDLK_KP_ENTER: return V::kReturn;
    case SDLK_SPACE: return V::kSpace;
    case SDLK_TAB: return V::kTab;
    case SDLK_BACKSPACE: return V::kBack;
    case SDLK_DELETE: return V::kDelete;
    case SDLK_INSERT: return V::kInsert;
    case SDLK_HOME: return V::kHome;
    case SDLK_END: return V::kEnd;
    case SDLK_PAGEUP: return V::kPrior;
    case SDLK_PAGEDOWN: return V::kNext;
    case SDLK_LEFT: return V::kLeft;
    case SDLK_RIGHT: return V::kRight;
    case SDLK_UP: return V::kUp;
    case SDLK_DOWN: return V::kDown;
    case SDLK_LSHIFT:
    case SDLK_RSHIFT: return V::kShift;
    case SDLK_LCTRL:
    case SDLK_RCTRL: return V::kControl;
    case SDLK_LALT:
    case SDLK_RALT: return V::kMenu;
    case SDLK_LGUI: return V::kLWin;
    case SDLK_RGUI: return V::kRWin;
    case SDLK_APPLICATION: return V::kApps;
    case SDLK_CAPSLOCK: return V::kCapital;
    case SDLK_NUMLOCKCLEAR: return V::kNumLock;
    case SDLK_SCROLLLOCK: return V::kScroll;
    case SDLK_PRINTSCREEN: return V::kSnapshot;
    case SDLK_PAUSE: return V::kPause;
    case SDLK_GRAVE: return V::kOem3;
    case SDLK_MINUS: return V::kOemMinus;
    case SDLK_EQUALS: return V::kOemPlus;
    case SDLK_COMMA: return V::kOemComma;
    case SDLK_PERIOD: return V::kOemPeriod;
    case SDLK_SEMICOLON: return V::kOem1;
    case SDLK_SLASH: return V::kOem2;
    case SDLK_BACKSLASH: return V::kOem5;
    case SDLK_LEFTBRACKET: return V::kOem4;
    case SDLK_RIGHTBRACKET: return V::kOem6;
    case SDLK_APOSTROPHE: return V::kOem7;
    default: return V::kNone;
  }
}

// Which keys are held, by their Windows numbers, and the screen's size in its own pixels: for the game's own files, on any thread
// (xx/linux/windows.h)
std::atomic<bool> g_keys_held[256];
std::atomic<int> g_screen_width{1280}, g_screen_height{800};

void NoteScreen(SDL_Window* window) {
  const SDL_DisplayID display = window ? SDL_GetDisplayForWindow(window) : SDL_GetPrimaryDisplay();
  const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(display);
  if (!mode || mode->w <= 0 || mode->h <= 0) return;
  g_screen_width = int(float(mode->w) * mode->pixel_density + 0.5f);
  g_screen_height = int(float(mode->h) * mode->pixel_density + 0.5f);
}

}  // namespace

bool KeyHeld(int windows_key) { return windows_key > 0 && windows_key < 256 && g_keys_held[windows_key]; }

int ScreenSize(bool height) {
  static const bool once = (NoteScreen(nullptr), true);  // (first asked for on the first thread, before there is a window)
  (void)once;
  return height ? g_screen_height : g_screen_width;
}

bool MetalLayerSurface::GetSizeImpl(uint32_t& width_out, uint32_t& height_out) const {
  int w = 0, h = 0;
  if (!SDL_GetWindowSizeInPixels(window_, &w, &h) || w <= 0 || h <= 0) return false;
  width_out = uint32_t(w);
  height_out = uint32_t(h);
  return true;
}

std::unique_ptr<Window> Window::Create(WindowedAppContext& app_context, const std::string_view title,
                                       uint32_t desired_logical_width, uint32_t desired_logical_height) {
  return std::make_unique<SDLWindow>(
      static_cast<SDLWindowedAppContext&>(app_context), title,
      Resolve(REXCVAR_GET(window_width), "window_width", REXCVAR_GET(video_mode_width), "video_mode_width", false,
              desired_logical_width),
      Resolve(REXCVAR_GET(window_height), "window_height", REXCVAR_GET(video_mode_height), "video_mode_height", true,
              desired_logical_height));
}

SDLWindow::SDLWindow(SDLWindowedAppContext& app_context, const std::string_view title, uint32_t desired_logical_width,
                     uint32_t desired_logical_height)
    : Window(app_context, title, desired_logical_width, desired_logical_height), context_(app_context) {}

SDLWindow::~SDLWindow() {
  EnterDestructor();
  DestroyNative();
}

void SDLWindow::DestroyNative() {
  if (!window_) return;
  SDL_RemoveEventWatch(&SDLWindow::Watch, this);
  if (context_.window_ == this) context_.window_ = nullptr;
  if (pointer_hidden_) SDL_ShowCursor();
  pointer_hidden_ = false;
  SDL_Window* window = window_;
  window_ = nullptr;
  if (view_) SDL_Metal_DestroyView(static_cast<SDL_MetalView>(view_));
  view_ = nullptr;
  SDL_DestroyWindow(window);
}

bool SDLWindow::OpenImpl() {
  // No larger than what the screen has room for
  int w = int(GetDesiredLogicalWidth()), h = int(GetDesiredLogicalHeight());
  SDL_DisplayID display = SDL_GetPrimaryDisplay();
  if (const int32_t wanted = REXCVAR_GET(monitor); wanted > 0) {
    int count = 0;
    if (SDL_DisplayID* all = SDL_GetDisplays(&count)) {
      if (wanted <= count) display = all[wanted - 1];
      SDL_free(all);
    }
  }
  SDL_Rect room;
  if (SDL_GetDisplayUsableBounds(display, &room) && room.w > 0 && room.h > 40) {
    const double fit = std::min({1.0, double(room.w) / w, double(room.h - 32) / h});  // (32: the title bar)
    w = std::max(160, int(w * fit)), h = std::max(120, int(h * fit));
  }
  window_ = SDL_CreateWindow(GetTitle().c_str(), w, h,
                             SDL_WINDOW_METAL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
  if (!window_) {
    REXLOG_ERROR("SDL: Failed to create the window: {}", SDL_GetError());
    return false;
  }
  view_ = SDL_Metal_CreateView(window_);
  if (!view_) {
    REXLOG_ERROR("SDL: Failed to create the window's Metal layer: {}", SDL_GetError());
    SDL_DestroyWindow(window_);
    window_ = nullptr;
    return false;
  }
  context_.window_ = this;
  SDL_AddEventWatch(&SDLWindow::Watch, this);
  SDL_SetWindowPosition(window_, SDL_WINDOWPOS_CENTERED_DISPLAY(display), SDL_WINDOWPOS_CENTERED_DISPLAY(display));
  NoteScreen(window_);
  if (IsFullscreen()) SDL_SetWindowFullscreen(window_, true);
  SDL_ShowWindow(window_);
  SDL_RaiseWindow(window_);
  pointer_moved_ = SDL_GetTicks();
  ApplyNewCursorVisibility(CursorVisibility::kVisible);

  WindowDestructionReceiver destroyed(this);
  int pixels_w = 0, pixels_h = 0;
  SDL_GetWindowSizeInPixels(window_, &pixels_w, &pixels_h);
  OnActualSizeUpdate(uint32_t(std::max(0, pixels_w)), uint32_t(std::max(0, pixels_h)), destroyed);
  if (destroyed.IsWindowDestroyedOrClosed()) return true;
  if (SDL_GetWindowFlags(window_) & SDL_WINDOW_INPUT_FOCUS) OnFocusUpdate(true, destroyed);
  return true;
}

// Sizes in the window are counted in points; a Retina screen has two pixels to one.
uint32_t SDLWindow::GetLatestDpiImpl() const {
  const float density = window_ ? SDL_GetWindowPixelDensity(window_) : 1.0f;
  return uint32_t(float(GetMediumDpi()) * (density > 0 ? density : 1.0f) + 0.5f);
}

// (Its size isn't the player's own choice then. Full screen by the green button: the sizes come before the word of it.)
bool SDLWindow::IsMaximized() const {
  return window_ && (SDL_GetWindowFlags(window_) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN));
}

void SDLWindow::RequestCloseImpl() {
  close_requested_ = true;  // (in the loop: whoever asks may still need the window)
  context_.Wake();
}

void SDLWindow::ApplyNewFullscreen() {
  if (window_) SDL_SetWindowFullscreen(window_, IsFullscreen());
}

void SDLWindow::ApplyNewTitle() {
  if (window_) SDL_SetWindowTitle(window_, GetTitle().c_str());
}

void SDLWindow::ApplyNewMouseCapture() { SDL_CaptureMouse(true); }
void SDLWindow::ApplyNewMouseRelease() { SDL_CaptureMouse(false); }

void SDLWindow::ApplyNewCursorVisibility(CursorVisibility) {
  const bool hide = GetCursorVisibility() != CursorVisibility::kVisible;
  if (hide != pointer_hidden_) hide ? SDL_HideCursor() : SDL_ShowCursor();
  pointer_hidden_ = hide;
}

int SDLWindow::CursorTimeout() {
  if (GetCursorVisibility() != CursorVisibility::kAutoHidden || pointer_hidden_) return -1;
  const uint64_t since = SDL_GetTicks() - pointer_moved_;
  if (since >= kDefaultCursorAutoHideMilliseconds) {
    SDL_HideCursor();
    pointer_hidden_ = true;
    return -1;
  }
  return int(kDefaultCursorAutoHideMilliseconds - since);
}

void SDLWindow::FocusImpl() {
  if (window_) SDL_RaiseWindow(window_);
}

std::unique_ptr<Surface> SDLWindow::CreateSurfaceImpl(Surface::TypeFlags allowed_types) {
  void* layer = view_ ? SDL_Metal_GetLayer(static_cast<SDL_MetalView>(view_)) : nullptr;
  if (!layer || !(allowed_types & Surface::kTypeFlag_MetalLayer)) return nullptr;
  return std::make_unique<MetalLayerSurface>(window_, layer);
}

void SDLWindow::RequestPaintImpl() {
  paint_requested_ = true;
  context_.Wake();
}

void SDLWindow::PaintIfRequested() {
  if (close_requested_) {
    close_requested_ = false;
    Close();
    return;
  }
  if (paint_requested_.exchange(false)) OnPaint();
}

void SDLWindow::Close() {
  WindowDestructionReceiver destroyed(this);
  OnBeforeClose(destroyed);
  if (destroyed.IsWindowDestroyed()) return;
  DestroyNative();
  OnAfterClose();
}

void SDLWindow::HandleSize() {
  int w = 0, h = 0;
  if (!window_ || !SDL_GetWindowSizeInPixels(window_, &w, &h)) return;
  WindowDestructionReceiver destroyed(this);
  OnActualSizeUpdate(uint32_t(std::max(0, w)), uint32_t(std::max(0, h)), destroyed);
}

// While the player drags the window's edge, macOS keeps the first thread inside SDL's own function: the loop stands still, but
// what SDL reports comes by here.
bool SDLWindow::Watch(void* user, SDL_Event* event) {
  auto* self = static_cast<SDLWindow*>(user);
  if ((event->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || event->type == SDL_EVENT_WINDOW_EXPOSED) && self->window_ &&
      self->context_.IsInUIThread() && self->phase() == Phase::kOpen && event->window.windowID == SDL_GetWindowID(self->window_)) {
    self->HandleSize();
  }
  return true;
}

void SDLWindow::HandleKey(const SDL_KeyboardEvent& event) {
  const VirtualKey key = FromSDL(event.key);
  if (const uint16_t number = uint16_t(key); number && number < 256) g_keys_held[number] = event.down;
  const bool shift = event.mod & SDL_KMOD_SHIFT, ctrl = event.mod & SDL_KMOD_CTRL, alt = event.mod & SDL_KMOD_ALT,
             super = event.mod & SDL_KMOD_GUI;
  WindowDestructionReceiver destroyed(this);
  KeyEvent e(this, key, 1, event.down ? event.repeat : true, shift, ctrl, alt, super);
  if (!event.down) {
    OnKeyUp(e, destroyed);
    return;
  }
  OnKeyDown(e, destroyed);
  if (destroyed.IsWindowDestroyedOrClosed() || super) return;
  // The letter that the key gives, for text fields
  const SDL_Keycode letter = SDL_GetKeyFromScancode(event.scancode, event.mod, false);
  if (!letter || (letter & (SDLK_SCANCODE_MASK | SDLK_EXTENDED_MASK))) return;
  KeyEvent text(this, VirtualKey(letter), 1, event.repeat, shift, ctrl, alt, super);
  OnKeyChar(text, destroyed);
}

void SDLWindow::HandleMouse(const SDL_Event& event) {
  const float density = std::max(1.0f, SDL_GetWindowPixelDensity(window_));
  const auto pixel = [density](float at) { return int32_t(at * density); };
  WindowDestructionReceiver destroyed(this);
  switch (event.type) {
    case SDL_EVENT_MOUSE_MOTION: {
      pointer_moved_ = SDL_GetTicks();
      if (GetCursorVisibility() == CursorVisibility::kAutoHidden && pointer_hidden_) {
        SDL_ShowCursor();
        pointer_hidden_ = false;
      }
      MouseEvent e(this, MouseEvent::Button::kNone, pixel(event.motion.x), pixel(event.motion.y));
      OnMouseMove(e, destroyed);
    } break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP: {
      auto button = MouseEvent::Button::kNone;
      switch (event.button.button) {
        case SDL_BUTTON_LEFT: button = MouseEvent::Button::kLeft; break;
        case SDL_BUTTON_RIGHT: button = MouseEvent::Button::kRight; break;
        case SDL_BUTTON_MIDDLE: button = MouseEvent::Button::kMiddle; break;
        case SDL_BUTTON_X1: button = MouseEvent::Button::kX1; break;
        case SDL_BUTTON_X2: button = MouseEvent::Button::kX2; break;
        default: break;
      }
      MouseEvent e(this, button, pixel(event.button.x), pixel(event.button.y));
      event.button.down ? OnMouseDown(e, destroyed) : OnMouseUp(e, destroyed);
    } break;
    case SDL_EVENT_MOUSE_WHEEL: {
      const float turn = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.0f : 1.0f;
      MouseEvent e(this, MouseEvent::Button::kNone, pixel(event.wheel.mouse_x), pixel(event.wheel.mouse_y),
                   int32_t(event.wheel.x * turn * MouseEvent::kScrollPerDetent),
                   int32_t(event.wheel.y * turn * MouseEvent::kScrollPerDetent));
      OnMouseWheel(e, destroyed);
    } break;
    default: break;
  }
}

void SDLWindow::HandleEvent(const SDL_Event& event) {
  if (!window_) return;
  switch (event.type) {
    case SDL_EVENT_QUIT:  // (Cmd+Q)
      close_requested_ = true;
      return;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
      HandleKey(event.key);
      return;
    case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
    case SDL_EVENT_MOUSE_WHEEL:
      HandleMouse(event);
      return;
    case SDL_EVENT_DROP_FILE: {
      if (!event.drop.data) return;
      WindowDestructionReceiver destroyed(this);
      FileDropEvent e(this, std::filesystem::path(event.drop.data));
      OnFileDrop(e, destroyed);
      return;
    }
    default: break;
  }
  if (event.type < SDL_EVENT_WINDOW_FIRST || event.type > SDL_EVENT_WINDOW_LAST || event.window.windowID != SDL_GetWindowID(window_))
    return;
  switch (event.type) {
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
      close_requested_ = true;
      break;
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
      HandleSize();
      break;
    case SDL_EVENT_WINDOW_EXPOSED:
      paint_requested_ = true;
      break;
    // By the green button. (The game's own wish is known already.)
    case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
      OnDesiredFullscreenUpdate(true);
      break;
    case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
      OnDesiredFullscreenUpdate(false);
      break;
    case SDL_EVENT_WINDOW_DISPLAY_CHANGED: {
      NoteScreen(window_);
      MonitorUpdateEvent e(this, false);
      OnMonitorUpdate(e);
    } break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
    case SDL_EVENT_WINDOW_FOCUS_LOST: {
      const bool now = event.type == SDL_EVENT_WINDOW_FOCUS_GAINED;
      if (!now) {
        for (auto& held : g_keys_held) held = false;
      }
      WindowDestructionReceiver destroyed(this);
      OnFocusUpdate(now, destroyed);
    } break;
    default: break;
  }
}

// The game has no menu bar of its own on the Mac.
std::unique_ptr<MenuItem> MenuItem::Create(Type type, const std::string& text, const std::string& hotkey,
                                           std::function<void()> callback) {
  struct Plain final : MenuItem {
    Plain(Type type, const std::string& text, const std::string& hotkey, std::function<void()> callback)
        : MenuItem(type, text, hotkey, std::move(callback)) {}
  };
  return std::make_unique<Plain>(type, text, hotkey, std::move(callback));
}

}  // namespace rex::ui
