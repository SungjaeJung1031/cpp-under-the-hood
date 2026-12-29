// Internal and external fragmentation in glibc malloc, checked with mallinfo2().
#include <cstddef>
#include <cstdlib>
#include <vector>

#include "check.hpp"
#include "heap_stats.hpp"

constexpr int kN = 100'000;

// The blocks are never freed: a freed one would be reused by the next call and skew its count.
double bytes_per_block(std::size_t request) {
  static std::vector<std::vector<void*>> live = [] {
    std::vector<std::vector<void*>> v;
    v.reserve(16);  // growing it would leave small free chunks behind
    return v;
  }();
  auto& blocks = live.emplace_back(kN);
  const std::size_t before = heap_used();
  for (auto& p : blocks) p = std::malloc(request);
  return static_cast<double>(heap_used() - before) / kN;
}

void internal() {
  CHECK(bytes_per_block(8) == 32.0);  // 8 bytes asked, 32 used
  CHECK(bytes_per_block(16) == 32.0);
  CHECK(bytes_per_block(24) == 32.0);
  CHECK(bytes_per_block(25) == 48.0);
  CHECK(bytes_per_block(33) == 48.0);
  CHECK(bytes_per_block(64) == 80.0);
  CHECK(bytes_per_block(100) == 112.0);
}

void external() {
  // The bookkeeping vectors come first, so they don't disturb the measurements.
  std::vector<void*> blocks(kN), bigger(kN / 4), same(kN / 2);

  for (auto& p : blocks) p = std::malloc(512);           // 1. 53 MB heap
  for (int i = 0; i < kN; i += 2) std::free(blocks[i]);  // 2. free every other one
  CHECK(heap_free() > 25'000'000);                       //    ~26 MB free

  const std::size_t size_before = heap_size();
  for (auto& p : bigger) p = std::malloc(1000);   // 3. ask for 25 MB
  CHECK(heap_size() - size_before > 24'000'000);  //    heap still grows ~25 MB

  const std::size_t size_before_same = heap_size();
  for (auto& p : same) p = std::malloc(512);  // 4. same size as the holes
  CHECK(heap_size() <= size_before_same);     //    fits, no growth

  for (int i = 1; i < kN; i += 2) std::free(blocks[i]);
  for (void* p : bigger) std::free(p);
  for (void* p : same) std::free(p);
}

int main() {
  mallopt(M_MMAP_THRESHOLD, 128 * 1024);  // pin it, so the big vectors stay out of the heap
  internal();
  external();
}
