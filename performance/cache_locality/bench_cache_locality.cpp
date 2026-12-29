// Load latency by working-set size, loop order, vector vs list, and AoS vs SoA.
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <list>
#include <numeric>
#include <random>
#include <vector>

#include "bench.hpp"
#include "particle.hpp"

struct alignas(64) Node {  // one node per cache line
  Node* next;
};

double latency_ns(std::size_t bytes, bool random_order) {
  const std::size_t n = bytes / sizeof(Node);
  std::vector<Node> nodes(n);
  std::vector<std::size_t> order(n);
  std::iota(order.begin(), order.end(), std::size_t{0});
  if (random_order) std::shuffle(order.begin(), order.end(), std::mt19937_64(1));
  for (std::size_t i = 0; i < n; ++i) nodes[order[i]].next = &nodes[order[(i + 1) % n]];

  const std::size_t steps = std::max<std::size_t>(n, 5'000'000);
  Node* p = &nodes[order[0]];
  const double ns = best_ns(3, [&] {
    for (std::size_t i = 0; i < steps; ++i) p = p->next;  // each load needs the previous one
    keep(p);
  });
  return ns / static_cast<double>(steps);
}

void latency() {
  std::printf("%-12s %10s %10s\n", "working set", "random", "in order");
  for (std::size_t kib : {32, 256, 1024, 8 * 1024, 64 * 1024, 256 * 1024}) {
    std::printf("%8zu KiB %7.1f ns %7.1f ns\n", kib, latency_ns(kib * 1024, true),
                latency_ns(kib * 1024, false));
  }
}

void matrix() {
  constexpr std::size_t kN = 4096;
  const std::vector<int> m(kN * kN, 1);
  long sum = 0;
  const double row = best_ns(5, [&] {
    for (std::size_t i = 0; i < kN; ++i)
      for (std::size_t j = 0; j < kN; ++j) sum += m[i * kN + j];
    keep(sum);
  });
  const double column = best_ns(5, [&] {
    for (std::size_t j = 0; j < kN; ++j)
      for (std::size_t i = 0; i < kN; ++i) sum += m[i * kN + j];
    keep(sum);
  });
  std::printf("\nmatrix by row          %8.2f ms\nmatrix by column       %8.2f ms\n", row / 1e6,
              column / 1e6);
}

template <class Container>
double sum_ms(const Container& c) {
  return best_ns(5,
                 [&] {
                   long sum = 0;
                   for (int x : c) sum += x;
                   keep(sum);
                 }) /
         1e6;
}

void containers() {
  std::vector<int> keys(4'000'000);
  std::iota(keys.begin(), keys.end(), 0);
  std::shuffle(keys.begin(), keys.end(), std::mt19937(1));
  const std::vector<int> vec(keys.begin(), keys.end());
  const std::list<int> in_order(keys.begin(), keys.end());
  std::list<int> scattered(keys.begin(), keys.end());
  scattered.sort();  // relinks the nodes; their addresses don't change
  std::printf("\nvector                 %8.2f ms\n", sum_ms(vec));
  std::printf("list, nodes in order   %8.2f ms\n", sum_ms(in_order));
  std::printf("list, after sort()     %8.2f ms\n", sum_ms(scattered));
}

void layouts() {
  constexpr std::size_t kCount = 8'000'000;
  const std::vector<Particle> aos(kCount, Particle{1, 0, 0, 0, 0, 0, 0, 0});
  const std::vector<float> xs(kCount, 1.0f);
  const double a = best_ns(5, [&] {
    float s = 0;
    for (const Particle& p : aos) s += p.x;
    keep(s);
  });
  const double b = best_ns(5, [&] {
    float s = 0;
    for (float x : xs) s += x;
    keep(s);
  });
  std::printf("\narray of structs       %8.2f ms\nstruct of arrays       %8.2f ms\n", a / 1e6,
              b / 1e6);
}

int main() {
  latency();
  matrix();
  containers();
  layouts();
}
