// Frees the same half of the same blocks in two orders and asks glibc to give memory back.
// Usage: frag_demo alternate | frag_demo first-half   (one mode per process, for a clean heap)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <vector>

#include "heap_stats.hpp"

int main(int argc, char** argv) {
  const std::string_view mode = argc > 1 ? argv[1] : "";
  if (mode != "alternate" && mode != "first-half") {
    std::fprintf(stderr, "usage: %s alternate|first-half\n", argv[0]);
    return 2;
  }
  mallopt(M_MMAP_THRESHOLD, 128 * 1024);

  constexpr int kN = 100'000;
  std::vector<void*> blocks(kN);
  for (auto& p : blocks) {
    p = std::malloc(512);
    std::memset(p, 1, 512);  // touch every page
  }
  if (mode == "alternate") {
    for (int i = 0; i < kN; i += 2) std::free(blocks[i]);
  } else {
    for (int i = 0; i < kN / 2; ++i) std::free(blocks[i]);
  }

  const double before = static_cast<double>(rss_bytes()) / (1 << 20);
  const double free_mb = static_cast<double>(heap_free()) / (1 << 20);
  malloc_trim(0);
  std::printf("%-10s  free in heap %.0f MB   RSS %.0f MB -> %.0f MB after malloc_trim\n", argv[1],
              free_mb, before, static_cast<double>(rss_bytes()) / (1 << 20));
  // The remaining blocks are left to process exit.
}
