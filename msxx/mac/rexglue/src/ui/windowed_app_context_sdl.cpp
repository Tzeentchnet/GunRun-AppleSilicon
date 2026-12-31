// SPDX-License-Identifier: GPL-3.0-only
// See windowed_app_context_sdl.h
#include <rex/ui/windowed_app_context_sdl.h>

#include <cstdio>

#include <SDL3/SDL.h>

#include <rex/ui/window_sdl.h>

namespace rex::ui {

SDLWindowedAppContext::SDLWindowedAppContext() {
  SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0");
  SDL_SetHint(SDL_HINT_VIDEO_MAC_FULLSCREEN_MENU_VISIBILITY, "0");
  SDL_SetAppMetadata("Metal Slug XX", nullptr, nullptr);
  ready_ = SDL_InitSubSystem(SDL_INIT_VIDEO);
  if (!ready_) std::fprintf(stderr, "SDL: no window possible: %s\n", SDL_GetError());
  wake_event_ = SDL_RegisterEvents(1);
}

SDLWindowedAppContext::~SDLWindowedAppContext() {
  if (ready_) SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

void SDLWindowedAppContext::Wake() {
  if (woken_.exchange(true)) return;  // (one is on its way already)
  SDL_Event event{};
  event.type = wake_event_;
  if (!SDL_PushEvent(&event)) woken_ = false;
}

void SDLWindowedAppContext::NotifyUILoopOfPendingFunctions() { Wake(); }

void SDLWindowedAppContext::PlatformQuitFromUIThread() {
  quit_ = true;
  Wake();
}

void SDLWindowedAppContext::RunMainSDLLoop() {
  if (HasQuitFromUIThread()) return;
  while (!quit_) {
    SDL_Event event;
    if (SDL_WaitEventTimeout(&event, window_ ? window_->CursorTimeout() : -1)) {
      do {
        if (event.type == wake_event_) {
          // Before the functions run: one that is added meanwhile has to wake the loop again
          woken_ = false;
          ExecutePendingFunctionsFromUIThread();
        } else if (window_) {
          window_->HandleEvent(event);
        }
      } while (!quit_ && SDL_PollEvent(&event));
    }
    if (!quit_ && window_) window_->PaintIfRequested();
  }
  QuitFromUIThread();
}

}  // namespace rex::ui
