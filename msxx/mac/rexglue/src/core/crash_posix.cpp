// SPDX-License-Identifier: GPL-3.0-only
// See rex/crash_posix.h
#include <rex/crash_posix.h>

#include <execinfo.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace rex {

#ifdef __APPLE__
void InstallCrashReport() {}
void InstallCrashStack() {}
#else
namespace {
void Handler(int signal, siginfo_t* info, void* context) { ReportCrash(signal, info, context, nullptr); }
}  // namespace

void InstallCrashReport() {
  InstallCrashStack();
  void* warm[2];
  backtrace(warm, 2);  // (loads its library now: not possible inside a handler)
  struct sigaction action {};
  action.sa_sigaction = Handler;
  action.sa_flags = SA_SIGINFO | SA_ONSTACK;
  sigemptyset(&action.sa_mask);
  for (int signal : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT}) sigaction(signal, &action, nullptr);
}

void InstallCrashStack() {
  struct Stack {
    void* memory = nullptr;
    ~Stack() {
      if (!memory) return;
      stack_t off{};
      off.ss_flags = SS_DISABLE;
      sigaltstack(&off, nullptr);
      std::free(memory);
    }
  };
  static thread_local Stack stack;
  if (stack.memory) return;
  constexpr size_t kSize = 128 * 1024;
  if (!(stack.memory = std::malloc(kSize))) return;
  stack_t on{};
  on.ss_sp = stack.memory;
  on.ss_size = kSize;
  sigaltstack(&on, nullptr);
}
#endif

void ReportCrash(int signal, const siginfo_t* info, const void*, const char* note) {
  char line[256];
  const int size = std::snprintf(line, sizeof(line), "The game crashed: signal %d at %p%s%s\n", signal, info ? info->si_addr : nullptr,
                                 note ? ", " : "", note ? note : "");
  if (size > 0) (void)!write(STDERR_FILENO, line, std::min(size_t(size), sizeof(line) - 1));
  void* calls[64];
  backtrace_symbols_fd(calls, backtrace(calls, 64), STDERR_FILENO);
  struct sigaction usual {};
  usual.sa_handler = SIG_DFL;
  sigaction(signal, &usual, nullptr);
  raise(signal);
}

}  // namespace rex
