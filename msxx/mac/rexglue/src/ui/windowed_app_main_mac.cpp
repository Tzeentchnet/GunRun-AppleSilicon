// SPDX-License-Identifier: GPL-3.0-only
// Where the game's program begins on the Mac (windowed_app_main_posix.cpp for Linux)
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <rex/crash_posix.h>
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ui/windowed_app.h>
#include <rex/ui/windowed_app_context_sdl.h>

extern "C" int main(int argc, char** argv) {
  rex::InstallCrashReport();
  auto remaining = rex::cvar::Init(argc, argv);
  rex::cvar::ApplyEnvironment();
  rex::InitLoggingEarly();

  int result = EXIT_FAILURE;
  {
    rex::ui::SDLWindowedAppContext app_context;
    if (!app_context.ready()) return EXIT_FAILURE;
    std::unique_ptr<rex::ui::WindowedApp> app = rex::ui::GetWindowedAppCreator()(app_context);

    // Arguments without a name are those that the app expects, in its order
    const auto& names = app->GetPositionalOptions();
    std::map<std::string, std::string> parsed;
    for (size_t i = 0; i < std::min(remaining.size(), names.size()); ++i) parsed[names[i]] = remaining[i];
    app->SetParsedArguments(std::move(parsed));

    if (app->OnInitialize()) {
      app_context.RunMainSDLLoop();
      result = EXIT_SUCCESS;
    }
    app->InvokeOnDestroy();
  }
  rex::ShutdownLogging();
  return result;
}
