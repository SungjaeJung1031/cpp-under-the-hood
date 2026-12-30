# cpp-under-the-hood

[![CI](https://github.com/SungjaeJung1031/cpp-under-the-hood/actions/workflows/ci.yml/badge.svg)](https://github.com/SungjaeJung1031/cpp-under-the-hood/actions/workflows/ci.yml)

What C++ costs at run time: small programs behind the memory management and performance posts on
[my blog](https://sungjaejung1031.github.io/blog/). Each topic has a test that checks its claims
(allocation counts, addresses, copies, cache lines) and, where time matters, a benchmark.

## Memory management

| Topic | Code | Post |
|---|---|---|
| Stack frames, `malloc` chunks and their cost | [memory/stack_heap](memory/stack_heap) | [Stack and heap](https://sungjaejung1031.github.io/blog/cpp-topics/memory/stack-and-heap) |
| Internal and external fragmentation | [memory/fragmentation](memory/fragmentation) | [Memory fragmentation](https://sungjaejung1031.github.io/blog/cpp-topics/memory/fragmentation) |
| Arena, pool, `std::pmr` | [memory/custom_allocators](memory/custom_allocators) | [Custom allocators](https://sungjaejung1031.github.io/blog/cpp-topics/memory/custom-allocators) |
| Control blocks, atomic counts, cycles | [memory/smart_pointers](memory/smart_pointers) | [Smart pointers](https://sungjaejung1031.github.io/blog/cpp-topics/memory/smart-pointers) |
| glibc vs tcmalloc vs jemalloc | [memory/tcmalloc](memory/tcmalloc) | [tcmalloc](https://sungjaejung1031.github.io/blog/cpp-topics/memory/tcmalloc) |

## Performance fundamentals

| Topic | Code | Post |
|---|---|---|
| Benchmark rules: deleted work, noise, cold runs | [performance/measuring](performance/measuring) | [Measuring performance](https://sungjaejung1031.github.io/blog/cpp-topics/performance/measuring) |
| A slow program to profile and its two fixes, `at()` vs `[]` | [performance/profiling](performance/profiling) | [Profiling with gprofng](https://sungjaejung1031.github.io/blog/cpp-topics/performance/profiling) |
| Latency, loop order, `vector` vs `list`, AoS vs SoA | [performance/cache_locality](performance/cache_locality) | [Cache locality](https://sungjaejung1031.github.io/blog/cpp-topics/performance/cache-locality) |
| Copies, moves, `noexcept`, NRVO | [performance/move_semantics](performance/move_semantics) | [Move semantics](https://sungjaejung1031.github.io/blog/cpp-topics/performance/move-semantics) |
| vtables, lost inlining, `final`, CRTP, `std::variant` | [performance/virtual_functions](performance/virtual_functions) | [Virtual functions](https://sungjaejung1031.github.io/blog/cpp-topics/performance/virtual-functions) |

## Build and test

```sh
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

Requires Linux x86-64 with glibc 2.33+, CMake 3.20+ and a C++20 compiler. Tested with GCC 13 and
Clang 18 on Ubuntu 24.04, with and without ASan/UBSan.

## Benchmarks

The `bench_*` programs aren't part of `ctest`. Absolute numbers depend on the CPU, the core count
and the C library, so expect the ratios to match the posts, not the nanoseconds.

```sh
build/bench_stack_heap
MALLOC_MMAP_THRESHOLD_=131072 build/bench_stack_heap     # every 1 MiB block is a fresh mmap
build/bench_allocators
build/bench_shared_ptr                                   # contention rows need 4 cores
build/bench_cache_locality
build/bench_move
build/bench_virtual
build/bench_measuring
build/frag_demo alternate; build/frag_demo first-half

# Same binary, another allocator
LD_PRELOAD=/usr/lib/x86_64-linux-gnu/libtcmalloc_minimal.so.4 build/bench_malloc
LD_PRELOAD=/usr/lib/x86_64-linux-gnu/libjemalloc.so.2 build/rss_demo
```

## Traps

The programs in `traps/` are broken on purpose: `stack_overflow`, `double_owner` and
`non_virtual_destructor`. In an ASan build, `ctest` runs them and passes when the expected report
appears.

## License

MIT
