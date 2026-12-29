// Cost of malloc/free by size, and of a 32-int scratch buffer allocated three ways.
// Run with MALLOC_MMAP_THRESHOLD_=131072 to make every 1 MiB block a fresh mmap.
#include <array>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

#include "bench.hpp"

// Storing the pointer here keeps the compiler from deleting the malloc/free pair.
void* volatile g_sink;

double malloc_free_ns(std::size_t size, int iterations) {
  return best_ns(5,
                 [&] {
                   for (int i = 0; i < iterations; ++i) {
                     void* p = std::malloc(size);
                     g_sink = p;
                     static_cast<volatile char*>(p)[0] =
                         1;  // touch it: an mmapped page faults here
                     std::free(p);
                   }
                 }) /
         iterations;
}

int work(int* buf, int seed) {
  for (int i = 0; i < 32; ++i) buf[i] = seed + i;
  keep(*buf);
  int sum = 0;
  for (int i = 0; i < 32; ++i) sum += buf[i];
  return sum;
}

[[gnu::noinline]] int on_stack(int seed) {
  std::array<int, 32> buf;
  return work(buf.data(), seed);
}
[[gnu::noinline]] int on_heap(int seed) {
  auto buf = std::make_unique_for_overwrite<int[]>(32);
  return work(buf.get(), seed);
}
[[gnu::noinline]] int in_vector(int seed) {
  std::vector<int> buf(32);
  return work(buf.data(), seed);
}

template <class F>
double scratch_ns(F f) {
  constexpr int kCalls = 5'000'000;
  int sum = 0;
  const double ns = best_ns(5, [&] {
    for (int i = 0; i < kCalls; ++i) sum += f(i) & 1;
  });
  keep(sum);
  return ns / kCalls;
}

int main() {
  std::printf("malloc+free   32 B   %8.1f ns\n", malloc_free_ns(32, 10'000'000));
  std::printf("malloc+free  4 KiB   %8.1f ns\n", malloc_free_ns(4096, 10'000'000));
  std::printf("malloc+free  1 MiB   %8.1f ns\n", malloc_free_ns(1 << 20, 100'000));
  std::printf("scratch std::array   %8.1f ns\n", scratch_ns(on_stack));
  std::printf("scratch unique_ptr   %8.1f ns\n", scratch_ns(on_heap));
  std::printf("scratch std::vector  %8.1f ns\n", scratch_ns(in_vector));
}
