// SPDX-License-Identifier: GPL-3.0-only
// rex::thread::Fiber on the Mac. macOS has no working makecontext/swapcontext, so the switch is done here: the registers that a
// function has to keep go onto the stack that is left, and come back from the stack that is entered.
#include <rex/platform.h>

#include <rex/thread/fiber.h>

#include <libproc.h>
#include <pthread.h>
#include <sys/mman.h>
#include <unistd.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <mutex>
#include <vector>

#if !REX_ARCH_ARM64
#error "The switch between fibers is written for Apple silicon only."
#endif

namespace rex::thread {

namespace {

// x19 to x30, d8 to d15 (of v8 to v15 only the lower halves are kept, by the rules of the platform) and the rounding mode
constexpr size_t kSaved = 176;

__attribute__((naked, noinline)) void Switch(void** /*from*/, void* /*to*/) {
  __asm__ volatile(
      "sub sp, sp, #176\n"
      "stp x19, x20, [sp, #0]\n"
      "stp x21, x22, [sp, #16]\n"
      "stp x23, x24, [sp, #32]\n"
      "stp x25, x26, [sp, #48]\n"
      "stp x27, x28, [sp, #64]\n"
      "stp x29, x30, [sp, #80]\n"
      "stp d8, d9, [sp, #96]\n"
      "stp d10, d11, [sp, #112]\n"
      "stp d12, d13, [sp, #128]\n"
      "stp d14, d15, [sp, #144]\n"
      "mrs x9, fpcr\n"
      "str x9, [sp, #160]\n"
      "mov x9, sp\n"
      "str x9, [x0]\n"
      "mov sp, x1\n"
      "ldr x9, [sp, #160]\n"
      "msr fpcr, x9\n"
      "ldp x19, x20, [sp, #0]\n"
      "ldp x21, x22, [sp, #16]\n"
      "ldp x23, x24, [sp, #32]\n"
      "ldp x25, x26, [sp, #48]\n"
      "ldp x27, x28, [sp, #64]\n"
      "ldp x29, x30, [sp, #80]\n"
      "ldp d8, d9, [sp, #96]\n"
      "ldp d10, d11, [sp, #112]\n"
      "ldp d12, d13, [sp, #128]\n"
      "ldp d14, d15, [sp, #144]\n"
      "add sp, sp, #176\n"
      "ret\n");
}

// A fiber may destroy itself (its thread ends next) and still stands on its stack then: the stack waits here for the thread's end.
struct LeftStack {
  void* stack;
  size_t size;
  uint64_t thread;
};
std::mutex g_left_mutex;
std::vector<LeftStack> g_left;

bool Lives(uint64_t thread) {
  proc_threadinfo info;
  return proc_pidinfo(getpid(), PROC_PIDTHREADID64INFO, thread, &info, sizeof(info)) == int(sizeof(info));
}

void FreeLeftStacks() {
  std::lock_guard<std::mutex> lock(g_left_mutex);
  std::erase_if(g_left, [](const LeftStack& left) {
    if (Lives(left.thread)) return false;
    munmap(left.stack, left.size);
    return true;
  });
}

}  // namespace

thread_local Fiber* Fiber::tls_current_ = nullptr;

// The first thing a new fiber runs. Nothing called it, so there is nothing to go back to.
void EnterFiber() {
  Fiber::Trampoline();
  std::abort();
}

Fiber* Fiber::ConvertCurrentThread() {
  auto* f = new Fiber();
  f->is_thread_fiber_ = true;
  tls_current_ = f;
  return f;
}

Fiber* Fiber::Create(size_t stack_size, void (*entry)(void*), void* arg) {
  FreeLeftStacks();
  // At least what the game's program asks for each fiber on Windows (1 MB); only what is used costs memory. The lowest page stays
  // closed: running over the end stops the program there, not in somebody else's memory.
  const size_t page = size_t(getpagesize());
  const size_t size = ((std::max<size_t>(stack_size, 1024 * 1024) + page - 1) & ~(page - 1)) + page;
  void* stack = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
  if (stack == MAP_FAILED) return nullptr;
  if (mprotect(stack, page, PROT_NONE) != 0) {
    munmap(stack, size);
    return nullptr;
  }
  auto* f = new Fiber();
  f->entry_ = entry;
  f->arg_ = arg;
  f->stack_ = stack;
  f->stack_size_ = size;
  // As if it had been left at EnterFiber's first instruction
  auto* saved = reinterpret_cast<uint64_t*>(static_cast<char*>(stack) + size - kSaved);
  std::fill_n(saved, kSaved / sizeof(uint64_t), uint64_t(0));
  saved[11] = reinterpret_cast<uint64_t>(&EnterFiber);  // x30
  uint64_t fpcr;
  __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr));
  saved[20] = fpcr;
  f->sp_ = saved;
  return f;
}

/*static*/ void Fiber::Trampoline() {
  Fiber* f = tls_current_;
  f->entry_(f->arg_);
}

void Fiber::SwitchTo(Fiber* target) {
  Fiber* from = tls_current_;
  if (from == target) return;
  tls_current_ = target;
  Switch(&from->sp_, target->sp_);
}

void Fiber::Destroy() {
  FreeLeftStacks();
  const bool running = this == tls_current_;
  // Only the caller's own: a finished thread's fiber is destroyed on the thread that lets go of it last, and that one goes on
  // switching.
  if (running) tls_current_ = nullptr;
  if (stack_) {
    if (running) {
      uint64_t thread = 0;
      pthread_threadid_np(nullptr, &thread);
      std::lock_guard<std::mutex> lock(g_left_mutex);
      g_left.push_back({stack_, stack_size_, thread});
    } else {
      munmap(stack_, stack_size_);
    }
  }
  delete this;
}

}  // namespace rex::thread
