#pragma once
// A bump arena, a fixed-size pool, and standard Allocator adaptors for both. Single-threaded.
#include <algorithm>
#include <cstddef>
#include <memory>
#include <new>
#include <vector>

class Arena {
 public:
  Arena(void* buffer, std::size_t size)
      : begin_(static_cast<std::byte*>(buffer)), cur_(begin_), end_(begin_ + size) {}

  void* allocate(std::size_t size, std::size_t align = alignof(std::max_align_t)) {
    void* p = cur_;
    std::size_t space = static_cast<std::size_t>(end_ - cur_);
    if (!std::align(align, size, p, space)) throw std::bad_alloc{};  // round up to `align`
    cur_ = static_cast<std::byte*>(p) + size;
    return p;
  }
  void reset() noexcept { cur_ = begin_; }  // "free" everything at once
  std::size_t used() const noexcept { return static_cast<std::size_t>(cur_ - begin_); }

 private:
  std::byte* begin_;
  std::byte* cur_;
  std::byte* end_;
};

// Hands out blocks of BlockSize bytes, aligned for any type up to pointer alignment.
template <std::size_t BlockSize, std::size_t BlocksPerChunk = 1024>
class Pool {
  struct Node {
    Node* next;
  };
  static_assert(BlockSize >= sizeof(Node) && BlockSize % alignof(Node) == 0);

 public:
  static constexpr std::size_t block_size = BlockSize;
  static constexpr std::size_t block_align = alignof(Node);

  Pool() = default;
  Pool(const Pool&) = delete;
  Pool& operator=(const Pool&) = delete;

  void* allocate() {
    if (!free_) grow();  // carve a new chunk into blocks
    Node* n = free_;
    free_ = n->next;  // pop
    return n;
  }
  void deallocate(void* p) noexcept {
    free_ = ::new (p) Node{free_};  // push
  }

 private:
  void grow() {
    chunks_.push_back(std::make_unique_for_overwrite<std::byte[]>(BlockSize * BlocksPerChunk));
    std::byte* chunk = chunks_.back().get();
    for (std::size_t i = BlocksPerChunk; i-- > 0;) deallocate(chunk + i * BlockSize);
  }

  Node* free_ = nullptr;
  std::vector<std::unique_ptr<std::byte[]>> chunks_;
};

template <class T>
struct ArenaAllocator {
  using value_type = T;
  Arena* arena;

  explicit ArenaAllocator(Arena& a) noexcept : arena(&a) {}
  template <class U>
  ArenaAllocator(const ArenaAllocator<U>& o) noexcept : arena(o.arena) {}  // rebind

  T* allocate(std::size_t n) { return static_cast<T*>(arena->allocate(n * sizeof(T), alignof(T))); }
  void deallocate(T*, std::size_t) noexcept {}

  template <class U>
  bool operator==(const ArenaAllocator<U>& o) const noexcept {
    return arena == o.arena;
  }
};

// For node-based containers: allocates one node at a time.
template <class T, class PoolT>
struct PoolAllocator {
  using value_type = T;
  template <class U>
  struct rebind {
    using other = PoolAllocator<U, PoolT>;
  };
  PoolT* pool;

  explicit PoolAllocator(PoolT& p) noexcept : pool(&p) {}
  template <class U>
  PoolAllocator(const PoolAllocator<U, PoolT>& o) noexcept : pool(o.pool) {}

  T* allocate(std::size_t n) {
    static_assert(sizeof(T) <= PoolT::block_size && alignof(T) <= PoolT::block_align);
    if (n != 1) throw std::bad_alloc{};
    return static_cast<T*>(pool->allocate());
  }
  void deallocate(T* p, std::size_t) noexcept { pool->deallocate(p); }

  template <class U>
  bool operator==(const PoolAllocator<U, PoolT>& o) const noexcept {
    return pool == o.pool;
  }
};
