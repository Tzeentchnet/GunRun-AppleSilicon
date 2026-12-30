// SPDX-License-Identifier: GPL-3.0-only
// What is said when the game crashes. macOS writes a full report of its own (Console, "Crash Reports"), so on the Mac the first
// two do nothing and leave the signal to the system.
#pragma once
#include <csignal>

namespace rex {
void InstallCrashReport();  // once, at the start of main
void InstallCrashStack();   // on every thread that runs the game's code: a stack for the handler itself
// Says what happened and lets the program end with the signal. note may be null.
void ReportCrash(int signal, const siginfo_t* info, const void* context, const char* note);
}  // namespace rex
