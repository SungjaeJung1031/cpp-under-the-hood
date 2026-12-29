// Copy vs move of a large vector, and vector growth with and without a noexcept move.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "bench.hpp"

constexpr int kCount = 1'000'000;

template <bool kNoexcept>
struct Str {
  std::string s;
  explicit Str(const std::string& v) : s(v) {}
  Str(const Str&) = default;
  Str(Str&& o) noexcept(kNoexcept) : s(std::move(o.s)) {}  // the only difference
};

template <class E>
double push_ms(bool reserve) {
  const std::string text(48, 'x');
  return best_ns(10,
                 [&] {
                   std::vector<E> v;
                   if (reserve) v.reserve(kCount);
                   for (int i = 0; i < kCount; ++i) v.emplace_back(text);
                   keep(v);
                 }) /
         1e6;
}

template <class F>
double timed_ns(F f) {  // times f() but not the destruction of what it returns
  double best = 1e300;
  for (int i = 0; i < 10; ++i) {
    const auto start = std::chrono::steady_clock::now();
    const auto result = f();
    keep(result);
    const std::chrono::duration<double, std::nano> ns = std::chrono::steady_clock::now() - start;
    best = std::min(best, ns.count());
  }
  return best;
}

int main() {
  const std::vector<std::string> source(kCount, std::string(48, 'x'));
  std::printf("copy vector of 1M strings  %8.2f ms\n",
              timed_ns([&] { return std::vector<std::string>(source); }) / 1e6);

  double best_move = 1e300;
  std::vector<std::string> a = source;
  for (int i = 0; i < 100; ++i) {
    const auto start = std::chrono::steady_clock::now();
    std::vector<std::string> b = std::move(a);
    keep(b);
    const std::chrono::duration<double, std::micro> us = std::chrono::steady_clock::now() - start;
    best_move = std::min(best_move, us.count());
    a = std::move(b);
  }
  std::printf("move the same vector       %8.3f us\n", best_move);

  std::printf("push 1M, noexcept move     %8.2f ms\n", push_ms<Str<true>>(false));
  std::printf("push 1M, throwing move     %8.2f ms\n", push_ms<Str<false>>(false));
  std::printf("push 1M, reserve() first   %8.2f ms\n", push_ms<Str<true>>(true));
}
