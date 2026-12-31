// SPDX-License-Identifier: GPL-3.0-only
// The console has memory pages of 4 KB (and larger ones), Apple silicon only pages of 16 KB: up to four of the console's lie in one
// of the computer's. What such a page allows is what any of its four needs, so that nobody loses what is theirs. The graphics
// side's write watches (PhysicalHeap) close whole pages of the computer and work as before, only a little coarser.
#include <rex/math.h>
#include <rex/system/xmemory.h>

namespace rex::memory {

rex::memory::PageAccess ToPageAccess(uint32_t protect);  // (xmemory.cpp)

bool BaseHeap::SharesHostPages() const { return page_size_ < rex::memory::page_size(); }

void* BaseHeap::HostAlloc(uint8_t* address, uint32_t length, rex::memory::AllocationType type, rex::memory::PageAccess access) {
  if (!SharesHostPages()) return rex::memory::AllocFixed(address, length, type, access);
  const uintptr_t page = rex::memory::page_size();
  const uintptr_t from = reinterpret_cast<uintptr_t>(address), to = from + length;
  if (access == rex::memory::PageAccess::kNoAccess) {
    // Only pages that belong to this range alone (the closed first 64 KB of all)
    const uintptr_t first = (from + page - 1) & ~(page - 1), last = to & ~(page - 1);
    if (first < last &&
        !rex::memory::Protect(reinterpret_cast<void*>(first), last - first, rex::memory::PageAccess::kNoAccess, nullptr))
      return nullptr;
    return address;
  }
  // A page that can be read but not written is watched: it stays so, the first write to it opens it (TriggerCallbacks).
  for (uintptr_t at = from & ~(page - 1); at < to;) {
    size_t same = 0;
    rex::memory::PageAccess now;
    if (!rex::memory::QueryProtect(reinterpret_cast<void*>(at), same, now)) return nullptr;
    const uintptr_t end = std::min(at + same, (to + page - 1) & ~(page - 1));
    if (now == rex::memory::PageAccess::kNoAccess &&
        !rex::memory::Protect(reinterpret_cast<void*>(at), end - at, rex::memory::PageAccess::kReadWrite, nullptr))
      return nullptr;
    at = end;
  }
  return address;
}

// The most that any of the console's pages in this page of the computer allows
rex::memory::PageAccess PhysicalHeap::SystemPageAccess(uint32_t system_page) const {
  const uint64_t start = uint64_t(system_page) * system_page_size_;
  const uint32_t first = uint32_t(rex::sat_sub(uint32_t(start), host_address_offset_)) >> page_size_shift_;
  const uint64_t end = start + system_page_size_ - host_address_offset_;  // (the offset is smaller than a page of the computer)
  const uint32_t last = uint32_t(std::min<uint64_t>((end - 1) >> page_size_shift_, page_table_.size() - 1));
  auto most = rex::memory::PageAccess::kNoAccess;
  for (uint32_t i = first; i <= last; ++i) {
    const auto one = ToPageAccess(page_table_[i].current_protect);
    if (one == rex::memory::PageAccess::kReadWrite) return one;
    if (one == rex::memory::PageAccess::kReadOnly) most = one;
  }
  return most;
}

}  // namespace rex::memory
