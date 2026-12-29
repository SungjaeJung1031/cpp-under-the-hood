// Build and destroy a 200,000-node std::list<int> with five allocators.
#include <cstddef>
#include <cstdio>
#include <list>
#include <memory>
#include <memory_resource>

#include "allocators.hpp"
#include "bench.hpp"

constexpr int kNodes = 200'000;
constexpr int kRepeats = 30;

template <class List>
void fill(List& l) {
  for (int i = 0; i < kNodes; ++i) l.push_back(i);
  keep(l);
}

void report(const char* name, double ns) { std::printf("%-30s %6.2f ms\n", name, ns / 1e6); }

int main() {
  report("default (malloc)", best_ns(kRepeats, [] {
           std::list<int> l;
           fill(l);
         }));

  using NodePool = Pool<24>;  // a list<int> node: two pointers and an int
  NodePool pool;
  report("hand-written Pool<24>", best_ns(kRepeats, [&] {
           std::list<int, PoolAllocator<int, NodePool>> l{PoolAllocator<int, NodePool>(pool)};
           fill(l);
         }));

  constexpr std::size_t kBytes = kNodes * 32;
  const auto buffer = std::make_unique<std::byte[]>(kBytes);
  Arena arena(buffer.get(), kBytes);
  report("hand-written Arena", best_ns(kRepeats, [&] {
           {
             std::list<int, ArenaAllocator<int>> l{ArenaAllocator<int>(arena)};
             fill(l);
           }
           arena.reset();
         }));

  report("pmr::monotonic_buffer", best_ns(kRepeats, [] {
           std::pmr::monotonic_buffer_resource r;
           std::pmr::list<int> l(&r);
           fill(l);
         }));

  report("pmr::unsynchronized_pool", best_ns(kRepeats, [] {
           std::pmr::unsynchronized_pool_resource r;
           std::pmr::list<int> l(&r);
           fill(l);
         }));
}
