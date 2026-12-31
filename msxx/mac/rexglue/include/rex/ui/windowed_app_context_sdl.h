// SPDX-License-Identifier: GPL-3.0-only
// The main loop of the program on the Mac: SDL's events. They have to be read on the first thread there.
#pragma once
#include <atomic>
#include <cstdint>

#include <rex/ui/windowed_app_context.h>

union SDL_Event;

namespace rex::ui {

class SDLWindow;

class SDLWindowedAppContext final : public WindowedAppContext {
 public:
  SDLWindowedAppContext();
  ~SDLWindowedAppContext() override;

  bool ready() const { return ready_; }  // whether there is a screen at all

  void NotifyUILoopOfPendingFunctions() override;
  void PlatformQuitFromUIThread() override;
  void RunMainSDLLoop();

  // Wakes the loop up, from any thread
  void Wake();

 private:
  friend class SDLWindow;
  SDLWindow* window_ = nullptr;  // (the game has one)
  std::atomic<bool> woken_{false};
  uint32_t wake_event_ = 0;
  bool ready_ = false;
  bool quit_ = false;
};

}  // namespace rex::ui
