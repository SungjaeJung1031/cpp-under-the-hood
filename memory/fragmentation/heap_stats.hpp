#pragma once
#include <malloc.h>
#include <unistd.h>

#include <cstddef>
#include <cstdio>

inline std::size_t heap_used() { return mallinfo2().uordblks; }  // bytes in live chunks
inline std::size_t heap_free() { return mallinfo2().fordblks; }  // free bytes inside the heap
inline std::size_t heap_size() { return mallinfo2().arena; }     // bytes obtained with brk

inline std::size_t rss_bytes() {
  std::size_t total = 0, resident = 0;
  if (std::FILE* f = std::fopen("/proc/self/statm", "r")) {
    if (std::fscanf(f, "%zu %zu", &total, &resident) != 2) resident = 0;
    std::fclose(f);
  }
  return resident * static_cast<std::size_t>(sysconf(_SC_PAGESIZE));
}
