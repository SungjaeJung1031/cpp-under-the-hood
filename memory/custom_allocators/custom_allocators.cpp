// Arena, pool and std::pmr. The counting operator new proves what does not touch the heap.
#include <array>
#include <cstdint>
#include <list>
#include <map>
#include <memory_resource>
#include <string>
#include <type_traits>
#include <vector>

#include "allocators.hpp"
#include "check.hpp"
#include "counting_new.hpp"

std::uintptr_t addr(const void* p) { return reinterpret_cast<std::uintptr_t>(p); }

void arena_bumps() {
  alignas(8) std::byte buffer[24];
  Arena arena(buffer, sizeof(buffer));
  void* a = arena.allocate(1, 1);  // offset 0
  void* b = arena.allocate(8, 8);  // offset 8: 7 bytes of padding
  void* c = arena.allocate(4, 4);  // offset 16
  CHECK(addr(b) - addr(a) == 8);
  CHECK(addr(c) - addr(a) == 16);
  CHECK(arena.used() == 20);

  bool threw = false;
  try {
    arena.allocate(8, 8);
  } catch (const std::bad_alloc&) {
    threw = true;
  }
  CHECK(threw);

  arena.reset();
  CHECK(arena.allocate(1, 1) == a);
}

void pool_reuses() {
  Pool<32, 8> pool;
  void* x = pool.allocate();
  void* y = pool.allocate();
  CHECK(addr(y) - addr(x) == 32);  // packed back to back, no header
  pool.deallocate(x);
  CHECK(pool.allocate() == x);  // LIFO reuse
}

void arena_in_containers() {
  alignas(std::max_align_t) std::byte buffer[4096];
  const long heap_before = g_heap_allocs;
  Arena arena(buffer, sizeof(buffer));
  std::vector<int, ArenaAllocator<int>> v{ArenaAllocator<int>(arena)};
  std::list<int, ArenaAllocator<int>> l{ArenaAllocator<int>(arena)};
  for (int i = 0; i < 50; ++i) {
    v.push_back(i);
    l.push_back(i);  // allocates list nodes, not ints: the allocator is rebound
  }
  CHECK(v.back() == 49 && l.back() == 49);
  CHECK(g_heap_allocs == heap_before);

  // The catch: the allocator is part of the type.
  static_assert(!std::is_same_v<decltype(v), std::vector<int>>);
}

void pmr_monotonic() {
  const long heap_before = g_heap_allocs;
  std::array<std::byte, 8192> buffer;
  std::pmr::monotonic_buffer_resource arena(buffer.data(), buffer.size(),
                                            std::pmr::null_memory_resource());
  std::pmr::vector<std::pmr::string> names(&arena);
  names.reserve(4);
  names.emplace_back("a string long enough to need its own heap buffer");
  CHECK(names[0].get_allocator().resource() == &arena);  // propagated to the element
  CHECK(g_heap_allocs == heap_before);                   // zero heap allocations

  std::pmr::vector<int> on_heap;  // default resource: new/delete
  std::pmr::vector<int> in_arena(&arena);
  static_assert(std::is_same_v<decltype(on_heap), decltype(in_arena)>);

  // PITFALL: a copy gets the default resource, not the original's.
  const std::pmr::vector<int> copy(in_arena);
  CHECK(copy.get_allocator().resource() == std::pmr::get_default_resource());

  bool threw = false;  // null upstream: running out throws instead of using the heap
  try {
    in_arena.resize(10'000);
  } catch (const std::bad_alloc&) {
    threw = true;
  }
  CHECK(threw);
}

void pmr_pool() {
  std::pmr::unsynchronized_pool_resource pool;
  std::pmr::map<int, int> m(&pool);
  for (int i = 0; i < 1000; ++i) m[i] = i;
  const long heap_before = g_heap_allocs;
  for (int i = 0; i < 1000; i += 2) m.erase(i);
  for (int i = 0; i < 1000; i += 2) m[i] = i;
  CHECK(m.size() == 1000);
  CHECK(g_heap_allocs == heap_before);  // the freed nodes were reused
}

int main() {
  arena_bumps();
  pool_reuses();
  arena_in_containers();
  pmr_monotonic();
  pmr_pool();
}
