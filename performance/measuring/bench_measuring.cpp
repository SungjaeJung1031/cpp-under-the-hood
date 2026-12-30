// Why benchmarks need rules: deleted work, noise, and a cold first run.
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <numeric>
#include <vector>

#include "bench.hpp"

using Clock = std::chrono::steady_clock;

template <class F>
double time_ns(F&& f) {
  const auto start = Clock::now();
  f();
  return std::chrono::duration<double, std::nano>(Clock::now() - start).count();
}

int sum(const std::vector<int>& v) {
  int total = 0;
  for (int x : v) total += x;
  return total;
}

void deleted_work() {
  const std::vector<int> v(100'000, 1);
  const double unused = best_ns(100, [&] {
    int total = sum(v);
    (void)total;  // nobody reads it, so the compiler may delete the loop
  });
  const double used = best_ns(100, [&] {
    int total = sum(v);
    keep(total);
  });
  std::printf("result ignored        %10.0f ns\n", unused);
  std::printf("result kept           %10.0f ns\n", used);
}

void noise() {
  const std::vector<int> v(100'000, 1);
  std::vector<double> t(10'000);
  for (double& x : t) x = time_ns([&] { keep(sum(v)); });
  std::sort(t.begin(), t.end());
  std::printf("10,000 runs: fastest  %10.0f ns\n", t.front());
  std::printf("             median   %10.0f ns\n", t[t.size() / 2]);
  std::printf("             mean     %10.0f ns\n",
              std::accumulate(t.begin(), t.end(), 0.0) / static_cast<double>(t.size()));
  std::printf("             slowest  %10.0f ns\n", t.back());
}

void cold_start() {
  constexpr std::size_t kInts = 16 << 20;  // 64 MiB
  const auto p = std::make_unique_for_overwrite<int[]>(kInts);
  for (int run = 1; run <= 3; ++run) {
    const double ns = time_ns([&] {
      std::fill_n(p.get(), kInts, run);
      keep(p[0]);
    });
    std::printf("fill 64 MiB, run %d    %10.1f ms\n", run, ns / 1e6);
  }
}

int main() {
  deleted_work();
  noise();
  cold_start();
}
