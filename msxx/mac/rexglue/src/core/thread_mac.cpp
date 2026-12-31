// SPDX-License-Identifier: GPL-3.0-only
// Every thread but the first has a stack of 512 KB on the Mac, on Windows and Linux 1 to 8 MB: too little for the translated game
// and for the shader compilers. xx/linux/first.h puts this in the place of pthread_create, in all our C++ files.
#include <pthread.h>
#undef pthread_create

#include <cstddef>

extern "C" __attribute__((visibility("default"))) int xx_pthread_create(pthread_t* thread, const pthread_attr_t* given,
                                                                        void* (*run)(void*), void* with) {
  constexpr size_t kStack = 8 * 1024 * 1024;
  if (given) return pthread_create(thread, given, run, with);  // (somebody has thought about it: threading_posix.cpp)
  pthread_attr_t larger;
  if (pthread_attr_init(&larger) != 0) return pthread_create(thread, nullptr, run, with);
  pthread_attr_setstacksize(&larger, kStack);
  const int result = pthread_create(thread, &larger, run, with);
  pthread_attr_destroy(&larger);
  return result;
}
