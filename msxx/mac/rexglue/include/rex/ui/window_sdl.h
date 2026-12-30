// SPDX-License-Identifier: GPL-3.0-only
// The game's window on the Mac: SDL's, with a Metal layer for MoltenVK
#pragma once
#include <atomic>
#include <memory>
#include <string>

#include <rex/ui/window.h>
#include <rex/ui/windowed_app_context_sdl.h>

struct SDL_KeyboardEvent;
struct SDL_Window;

namespace rex::ui {

class SDLWindow final : public Window {
 public:
  SDLWindow(SDLWindowedAppContext& app_context, std::string_view title, uint32_t desired_logical_width,
            uint32_t desired_logical_height);
  ~SDLWindow() override;

  void* GetNativeWindowHandle() const override { return window_; }

 protected:
  uint32_t GetLatestDpiImpl() const override;
  bool IsMaximized() const override;

  bool OpenImpl() override;
  void RequestCloseImpl() override;

  void ApplyNewFullscreen() override;
  void ApplyNewTitle() override;
  void ApplyNewMouseCapture() override;
  void ApplyNewMouseRelease() override;
  void ApplyNewCursorVisibility(CursorVisibility old_cursor_visibility) override;
  void FocusImpl() override;

  std::unique_ptr<Surface> CreateSurfaceImpl(Surface::TypeFlags allowed_types) override;
  void RequestPaintImpl() override;

 private:
  friend class SDLWindowedAppContext;
  // From the loop. After either of them the window may be gone.
  void HandleEvent(const SDL_Event& event);
  void PaintIfRequested();
  int CursorTimeout();  // milliseconds until the pointer has to go, -1 if it doesn't

  void HandleSize();
  void HandleKey(const SDL_KeyboardEvent& event);
  void HandleMouse(const SDL_Event& event);
  void Close();
  void DestroyNative();
  static bool Watch(void* user, SDL_Event* event);

  SDLWindowedAppContext& context_;
  SDL_Window* window_ = nullptr;
  void* view_ = nullptr;  // SDL_MetalView
  std::atomic<bool> paint_requested_{false};
  bool close_requested_ = false;
  bool pointer_hidden_ = false;
  uint64_t pointer_moved_ = 0;  // when, in SDL's milliseconds
};

}  // namespace rex::ui
