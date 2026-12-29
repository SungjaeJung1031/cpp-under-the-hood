// TRAP: crashes on purpose. Recursion with a 1 KiB buffer per frame overflows the 8 MiB stack.
// AddressSanitizer reports "stack-overflow"; a normal build gets SIGSEGV.
#include <cstdio>

[[gnu::noinline]] int recurse(int depth) {
  volatile char buf[1024];
  buf[0] = static_cast<char>(depth);
  if (depth % 100 == 0) std::fprintf(stderr, "depth %d\n", depth);
  if (depth < 0) return 0;             // never true, but the compiler can't prove it
  return recurse(depth + 1) + buf[0];  // buf is read after the call: no tail call
}

int main() { return recurse(1); }
