// SPDX-License-Identifier: GPL-3.0-only
// rex/memory/utils.h on the Mac. What is different there: pages of 16 KB on Apple silicon, mmap has no way to say "only if the
// place is free", and there is no /proc/self/maps: the system answers what a page allows by itself, also inside a fault's handler.
#include <rex/memory/utils.h>

#include <fcntl.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include <rex/platform.h>

namespace rex::memory {

namespace {

int Flags(PageAccess access) {
  switch (access) {
    case PageAccess::kReadOnly: return PROT_READ;
    case PageAccess::kReadWrite: return PROT_READ | PROT_WRITE;
    case PageAccess::kExecuteReadOnly: return PROT_READ | PROT_EXEC;
    case PageAccess::kExecuteReadWrite: return PROT_READ | PROT_WRITE | PROT_EXEC;
    default: return PROT_NONE;
  }
}

PageAccess Access(vm_prot_t allowed) {
  if (!(allowed & VM_PROT_READ)) return PageAccess::kNoAccess;
  if (allowed & VM_PROT_EXECUTE) return allowed & VM_PROT_WRITE ? PageAccess::kExecuteReadWrite : PageAccess::kExecuteReadOnly;
  return allowed & VM_PROT_WRITE ? PageAccess::kReadWrite : PageAccess::kReadOnly;
}

// The mapping that `at` lies in, or the next one behind it
bool Region(uintptr_t at, uintptr_t& start, uintptr_t& end, vm_prot_t& allowed) {
  mach_vm_address_t address = at;
  mach_vm_size_t size = 0;
  vm_region_basic_info_data_64_t info;
  mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
  mach_port_t object = MACH_PORT_NULL;
  if (mach_vm_region(mach_task_self(), &address, &size, VM_REGION_BASIC_INFO_64, reinterpret_cast<vm_region_info_t>(&info), &count,
                     &object) != KERN_SUCCESS)
    return false;
  start = address;
  end = address + size;
  allowed = info.protection;
  return true;
}

bool FullyMapped(uintptr_t at, uintptr_t end) {
  while (at < end) {
    uintptr_t start, stop;
    vm_prot_t allowed;
    if (!Region(at, start, stop, allowed) || start > at) return false;
    at = stop;
  }
  return true;
}

// The whole pages that a range touches
void Whole(void* base, size_t length, uintptr_t& at, uintptr_t& end) {
  const uintptr_t page = page_size();
  at = reinterpret_cast<uintptr_t>(base) & ~(page - 1);
  end = (reinterpret_cast<uintptr_t>(base) + length + page - 1) & ~(page - 1);
}

bool Change(void* base, size_t length, int flags) {
  uintptr_t at, end;
  Whole(base, length, at, end);
  return mprotect(reinterpret_cast<void*>(at), end - at, flags) == 0;
}

// Only at the place that was asked for, and only if nothing is there: without MAP_FIXED the system takes another place instead.
void* MapAt(void* base, size_t length, int prot, int flags, int file, off_t offset) {
  void* result = mmap(base, length, prot, flags, file, offset);
  if (result == MAP_FAILED) return nullptr;
  if (base && result != base) {
    munmap(result, length);
    return nullptr;
  }
  return result;
}

}  // namespace

size_t page_size() {
  static const size_t size = size_t(getpagesize());
  return size;
}

size_t allocation_granularity() { return page_size(); }

// (needs a permission of the signed program, and nothing here is made while the game runs)
bool IsWritableExecutableMemorySupported() { return false; }

void* AllocFixed(void* base_address, size_t length, AllocationType allocation_type, PageAccess access) {
  const bool commit = allocation_type != AllocationType::kReserve;
  const int flags = commit ? Flags(access) : PROT_NONE;
  if (base_address) {
    uintptr_t at, end;
    Whole(base_address, length, at, end);
    if (FullyMapped(at, end)) {
      if (!commit) return nullptr;  // (taken already)
      return Change(base_address, length, flags) ? base_address : nullptr;
    }
  }
  return MapAt(base_address, length, flags, MAP_PRIVATE | MAP_ANON | (commit ? 0 : MAP_NORESERVE), -1, 0);
}

bool DeallocFixed(void* base_address, size_t length, DeallocationType deallocation_type) {
  if (!length) return false;
  if (deallocation_type == DeallocationType::kRelease) return munmap(base_address, length) == 0;
  if (!Change(base_address, length, PROT_NONE)) return false;
  madvise(base_address, length, MADV_FREE);
  return true;
}

bool Protect(void* base_address, size_t length, PageAccess access, PageAccess* out_old_access) {
  if (out_old_access) {
    size_t same;
    *out_old_access = PageAccess::kNoAccess;
    QueryProtect(base_address, same, *out_old_access);
  }
  return Change(base_address, length, Flags(access));
}

bool QueryProtect(void* base_address, size_t& length, PageAccess& access_out) {
  access_out = PageAccess::kNoAccess;
  length = 0;
  const uintptr_t at = reinterpret_cast<uintptr_t>(base_address);
  uintptr_t start, end;
  vm_prot_t allowed;
  if (!Region(at, start, end, allowed) || start > at) return false;
  length = end - at;
  access_out = Access(allowed);
  return true;
}

FileMappingHandle CreateFileMappingHandle(const std::filesystem::path& path, size_t length, PageAccess access, bool /*commit*/) {
  // A name of 31 characters at most. It goes at once, the memory lives on through the handle. The name that was asked for has only the
  // time in it: two games that began together got the same one, and the second didn't start. With this process's number it is its own.
  (void)path;
  const bool write = access == PageAccess::kReadWrite || access == PageAccess::kExecuteReadWrite;
  static std::atomic<unsigned> made{0};
  int file = -1;
  for (int tries = 0; file < 0 && tries < 50; ++tries) {
    const std::string name = "/rex_" + std::to_string(getpid()) + "_" + std::to_string(made++);
    file = shm_open(name.c_str(), (write ? O_RDWR : O_RDONLY) | O_CREAT | O_EXCL, 0600);
    if (file >= 0) shm_unlink(name.c_str());
    else if (errno != EEXIST && errno != EINTR) break;  // (there: left behind by a program with this number that was stopped in between)
  }
  if (file < 0) {
    std::fprintf(stderr, "The memory for the game can't be made: %s\n", std::strerror(errno));
    return kFileMappingHandleInvalid;
  }
  const size_t page = page_size();
  if (ftruncate(file, off_t((length + page - 1) & ~(page - 1))) != 0) {
    close(file);
    return kFileMappingHandleInvalid;
  }
  return FileMappingHandle(file);
}

void CloseFileMappingHandle(FileMappingHandle handle, const std::filesystem::path& /*path*/) { close(int(handle)); }

void* MapFileView(FileMappingHandle handle, void* base_address, size_t length, PageAccess access, size_t file_offset) {
  if (file_offset % page_size() != 0) return nullptr;
  return MapAt(base_address, length, Flags(access), MAP_SHARED, int(handle), off_t(file_offset));
}

bool UnmapFileView(FileMappingHandle /*handle*/, void* base_address, size_t length) { return munmap(base_address, length) == 0; }

}  // namespace rex::memory
