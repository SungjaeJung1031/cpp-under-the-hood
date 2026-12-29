#pragma once
// Small helpers shared by the benchmarks.
#include <algorithm>
#include <chrono>

// Make the compiler assume `value` is read here, so the work that produced it can't be deleted.
template <class T>
inline void keep(const T& value) {
  asm volatile("" : : "g"(&value) : "memory");
}

// Best-of-`repeats` wall time of f(), in nanoseconds. The minimum is the run with the least noise.
template <class F>
double best_ns(int repeats, F&& f) {
  double best = 1e300;
  for (int i = 0; i < repeats; ++i) {
    const auto start = std::chrono::steady_clock::now();
    f();
    const std::chrono::duration<double, std::nano> elapsed =
        std::chrono::steady_clock::now() - start;
    best = std::min(best, elapsed.count());
  }
  return best;
}
