// Where objects live, how stack frames are laid out, and how glibc rounds heap blocks.
#include <malloc.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "check.hpp"

int g_initialized = 1;
int g_zero;

// Distance from main's frame to the frame `depth` calls further down.
[[gnu::noinline]] std::ptrdiff_t depth_in_bytes(int depth, std::uintptr_t main_frame) {
  const auto here = reinterpret_cast<std::uintptr_t>(__builtin_frame_address(0));
  if (depth == 0) return static_cast<std::ptrdiff_t>(main_frame - here);
  volatile std::ptrdiff_t r = depth_in_bytes(depth - 1, main_frame);  // volatile: no tail call
  return r;
}

void print_addresses() {
  int local = 0;
  void* small = std::malloc(16);
  void* large = std::malloc(1 << 20);
  std::printf("code                 %p\n", reinterpret_cast<void*>(&print_addresses));
  std::printf("initialized global   %p\n", static_cast<void*>(&g_initialized));
  std::printf("zeroed global        %p\n", static_cast<void*>(&g_zero));
  std::printf("malloc(16)           %p\n", small);
  std::printf("malloc(1 << 20)      %p\n", large);
  std::printf("local                %p\n", static_cast<void*>(&local));
  std::free(large);
  std::free(small);
}

#ifdef GLIBC_MALLOC  // sanitizers replace malloc, so these hold only in a normal build
std::size_t usable(std::size_t request) {
  void* p = std::malloc(request);
  const std::size_t n = malloc_usable_size(p);
  std::free(p);
  return n;
}

void check_chunks() {
  // 8-byte header + payload, rounded to a multiple of 16, at least 32 bytes.
  CHECK(usable(1) == 24);
  CHECK(usable(24) == 24);
  CHECK(usable(25) == 40);

  // At or above the mmap threshold a block gets its own mapping: page-aligned, plus a 16-byte
  // header. Set the default explicitly in case MALLOC_MMAP_THRESHOLD_ is in the environment.
  mallopt(M_MMAP_THRESHOLD, 128 * 1024);
  void* large = std::malloc(1 << 20);
  CHECK(reinterpret_cast<std::uintptr_t>(large) % 4096 == 16);
  std::free(large);
}
#endif

int main() {
#ifdef GLIBC_MALLOC
  check_chunks();
#endif
  print_addresses();

  const auto main_frame = reinterpret_cast<std::uintptr_t>(__builtin_frame_address(0));
  const std::ptrdiff_t two = depth_in_bytes(1, main_frame);      // 2 frames below main
  const std::ptrdiff_t eleven = depth_in_bytes(10, main_frame);  // 11 frames below main
  CHECK(two > 0);
  CHECK(eleven > two);             // deeper call chain -> lower addresses
  CHECK((eleven - two) % 9 == 0);  // 9 more frames, all the same size
  std::printf("frame size           %td bytes\n", (eleven - two) / 9);
}
