// Three allocation patterns. Run the same binary under different allocators with LD_PRELOAD.
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <random>
#include <thread>
#include <vector>

#include "bench.hpp"

void* volatile g_sink;

double small_blocks() {
  constexpr int kOps = 20'000'000;
  return best_ns(3,
                 [] {
                   for (int i = 0; i < kOps; ++i) {
                     void* p = std::malloc(32);
                     g_sink = p;
                     std::free(p);
                   }
                 }) /
         kOps;
}

// Each thread keeps 1000 live objects of random sizes and replaces a random one on each step.
void churn_thread(unsigned seed, int ops) {
  std::minstd_rand rng(seed);
  std::vector<void*> live(1000, nullptr);
  std::uniform_int_distribution<int> size(16, 512), slot(0, 999);
  for (int i = 0; i < ops; ++i) {
    void*& p = live[static_cast<std::size_t>(slot(rng))];
    std::free(p);
    p = std::malloc(static_cast<std::size_t>(size(rng)));
  }
  for (void* p : live) std::free(p);
}

double churn(int threads) {
  constexpr int kOps = 5'000'000;
  return best_ns(3,
                 [&] {
                   std::vector<std::thread> pool;
                   for (int t = 0; t < threads; ++t) {
                     pool.emplace_back(churn_thread, static_cast<unsigned>(t + 1), kOps);
                   }
                   for (auto& t : pool) t.join();
                 }) /
         kOps;
}

// A producer allocates, a consumer frees, connected by a single-producer single-consumer ring.
double cross_thread() {
  constexpr std::size_t kOps = 5'000'000, kRing = 1024;
  struct Ring {
    alignas(64) std::atomic<std::size_t> head{0};
    alignas(64) std::atomic<std::size_t> tail{0};
    alignas(64) void* slots[kRing];
  };
  const auto ring = std::make_unique<Ring>();
  return best_ns(3,
                 [&] {
                   ring->head = 0;
                   ring->tail = 0;
                   std::thread consumer([&] {
                     for (std::size_t i = 0; i < kOps; ++i) {
                       while (ring->tail.load(std::memory_order_acquire) == i)
                         std::this_thread::yield();
                       std::free(ring->slots[i % kRing]);
                       ring->head.store(i + 1, std::memory_order_release);
                     }
                   });
                   for (std::size_t i = 0; i < kOps; ++i) {
                     void* p = std::malloc(64);
                     while (i - ring->head.load(std::memory_order_acquire) == kRing) {
                       std::this_thread::yield();
                     }
                     ring->slots[i % kRing] = p;
                     ring->tail.store(i + 1, std::memory_order_release);
                   }
                   consumer.join();
                 }) /
         static_cast<double>(kOps);
}

int main() {
  std::printf("32 B, one thread             %7.1f ns\n", small_blocks());
  for (int threads : {1, 2, 4}) {
    std::printf("random 16-512 B, %d thread(s) %7.1f ns\n", threads, churn(threads));
  }
  std::printf("malloc here, free there      %7.1f ns\n", cross_thread());
}
