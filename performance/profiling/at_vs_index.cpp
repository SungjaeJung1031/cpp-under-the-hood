// v[i] against v.at(i): how often the check runs, and what it costs.
//   at_vs_index          self-check and timings
//   at_vs_index count    call the two sums once each, for gcov and callgrind
#include <cstddef>
#include <cstdio>
#include <numeric>
#include <random>
#include <stdexcept>
#include <vector>

#include "bench.hpp"
#include "check.hpp"

[[gnu::noinline]] long sum_index(const std::vector<int>& v) {
  long total = 0;
  for (std::size_t i = 0; i < v.size(); ++i) {
    total += v[i];
  }
  return total;
}

[[gnu::noinline]] long sum_at(const std::vector<int>& v) {
  long total = 0;
  for (std::size_t i = 0; i < v.size(); ++i) {
    total += v.at(i);
  }
  return total;
}

[[gnu::noinline]] long pick_index(const std::vector<int>& v, const std::vector<std::size_t>& idx) {
  long total = 0;
  for (std::size_t i : idx) {
    total += v[i];
  }
  return total;
}

[[gnu::noinline]] long pick_at(const std::vector<int>& v, const std::vector<std::size_t>& idx) {
  long total = 0;
  for (std::size_t i : idx) {
    total += v.at(i);
  }
  return total;
}

int main(int argc, char**) {
  constexpr std::size_t kN = 4096;
  std::vector<int> v(kN);
  std::iota(v.begin(), v.end(), 0);
  std::mt19937 rng(1);
  std::vector<std::size_t> idx(kN);
  for (std::size_t& i : idx) i = rng() % kN;

  CHECK(sum_index(v) == sum_at(v));
  if (argc > 1) return 0;
  CHECK(pick_index(v, idx) == pick_at(v, idx));
  bool threw = false;
  try {
    pick_at(v, {kN});  // one past the end
  } catch (const std::out_of_range&) {
    threw = true;
  }
  CHECK(threw);

  const auto ns = [&](auto f) {
    constexpr int kCalls = 100;
    return best_ns(200,
                   [&] {
                     for (int k = 0; k < kCalls; ++k) {
                       keep(v);
                       keep(f());
                     }
                   }) /
           (kCalls * static_cast<double>(kN));
  };
  std::printf("in order   v[i]     %.2f ns\n", ns([&] { return sum_index(v); }));
  std::printf("in order   v.at(i)  %.2f ns\n", ns([&] { return sum_at(v); }));
  std::printf("any order  v[i]     %.2f ns\n", ns([&] { return pick_index(v, idx); }));
  std::printf("any order  v.at(i)  %.2f ns\n", ns([&] { return pick_at(v, idx); }));
}
