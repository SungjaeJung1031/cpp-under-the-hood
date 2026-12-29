// What passing a shared_ptr costs: by reference, by copy, and by copy under contention.
#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <thread>
#include <vector>

#include "bench.hpp"

struct Widget {
  int value = 1;
};

[[gnu::noinline]] int by_object(const Widget& w) { return w.value; }
[[gnu::noinline]] int by_cref(const std::shared_ptr<Widget>& p) { return p->value; }
[[gnu::noinline]] int by_copy(std::shared_ptr<Widget> p) { return p->value; }

constexpr int kCalls = 20'000'000;

template <class F>
double per_call(F f) {
  return best_ns(5,
                 [&] {
                   int sum = 0;
                   for (int i = 0; i < kCalls; ++i) sum += f();
                   keep(sum);
                 }) /
         kCalls;
}

// Wall time per copy when `threads` threads copy at once, from one pointer or from their own.
double contended(int threads, bool same_pointer) {
  constexpr int kCopies = 2'000'000;
  const auto shared = std::make_shared<Widget>();
  std::atomic<int> ready{0};
  std::atomic<bool> go{false};
  std::vector<std::thread> pool;
  for (int t = 0; t < threads; ++t) {
    pool.emplace_back([&] {
      const auto own = std::make_shared<Widget>();
      const std::shared_ptr<Widget>& source = same_pointer ? shared : own;
      ++ready;
      while (!go) {
      }
      int sum = 0;
      for (int i = 0; i < kCopies; ++i) sum += by_copy(source);
      keep(sum);
    });
  }
  while (ready != threads) {
  }
  const auto start = std::chrono::steady_clock::now();
  go = true;
  for (auto& t : pool) t.join();
  const std::chrono::duration<double, std::nano> ns = std::chrono::steady_clock::now() - start;
  return ns.count() / kCopies;
}

int main() {
  const auto p = std::make_shared<Widget>();

  // libstdc++ uses plain increments until the process starts its first thread.
  std::printf("copy, before any thread       %7.2f ns\n", per_call([&] { return by_copy(p); }));
  std::thread([] {}).join();

  std::printf("const Widget&                 %7.2f ns\n", per_call([&] { return by_object(*p); }));
  std::printf("const shared_ptr&             %7.2f ns\n", per_call([&] { return by_cref(p); }));
  std::printf("shared_ptr copy               %7.2f ns\n", per_call([&] { return by_copy(p); }));
  std::printf("4 threads, own pointers       %7.2f ns\n", contended(4, false));
  std::printf("2 threads, same pointer       %7.2f ns\n", contended(2, true));
  std::printf("4 threads, same pointer       %7.2f ns\n", contended(4, true));
}
