// What a virtual call costs, and where the cost comes from.
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <numeric>
#include <random>
#include <variant>
#include <vector>

#include "bench.hpp"
#include "ops.hpp"

// Returns the same reference, but the compiler no longer knows which object it refers to.
template <class T>
const T& hide(const T& object) {
  const T* p = &object;
  asm volatile("" : "+r"(p));
  return *p;
}

// ---- 1. One object, called once per element of an array that fits in L1 ----

struct NoInlineAdd {
  int k;
  [[gnu::noinline]] int apply(int x) const {
    asm volatile("");  // keeps the call from being optimized away as pure
    return x + k;
  }
};

template <class T>
[[gnu::noinline]] int sum(const T& op, const std::vector<int>& v) {
  int total = 0;
  for (int x : v) total += op.apply(x);
  return total;
}

template <class T>
double one_object_ns(const T& op) {
  std::vector<int> v(4096);
  std::iota(v.begin(), v.end(), 0);
  constexpr int kPasses = 500;
  int total = 0;
  const double ns = best_ns(30, [&] {
    for (int i = 0; i < kPasses; ++i) total += sum(hide(op), v);
  });
  keep(total);
  return ns / (kPasses * static_cast<double>(v.size()));
}

// ---- 2. Many objects of four types, visited in the order they were created ----

constexpr int kObjects = 65'536;

std::vector<int> make_types(bool shuffled) {
  std::vector<int> types(kObjects);
  for (int i = 0; i < kObjects; ++i) types[static_cast<std::size_t>(i)] = i / (kObjects / 4);
  if (shuffled) std::shuffle(types.begin(), types.end(), std::mt19937(1));
  return types;
}

template <class Pass>
double per_object_ns(Pass pass) {
  int total = 0;
  const double ns = best_ns(200, [&] { total += pass(); });
  keep(total);
  return ns / kObjects;
}

double virtual_ns(bool shuffled) {
  std::vector<std::unique_ptr<Op>> ops;
  ops.reserve(kObjects);
  for (int t : make_types(shuffled)) {
    switch (t) {
      case 0:
        ops.push_back(std::make_unique<Add>(t));
        break;
      case 1:
        ops.push_back(std::make_unique<Mul>(t));
        break;
      case 2:
        ops.push_back(std::make_unique<Xor>(t));
        break;
      default:
        ops.push_back(std::make_unique<Sub>(t));
        break;
    }
  }
  return per_object_ns([&] {
    int total = 0, i = 0;
    for (const auto& op : ops) total += op->apply(i++);
    return total;
  });
}

double variant_ns(bool shuffled) {
  using AnyOp = std::variant<PlainAdd, PlainMul, PlainXor, PlainSub>;
  std::vector<AnyOp> ops;
  ops.reserve(kObjects);
  for (int t : make_types(shuffled)) {
    switch (t) {
      case 0:
        ops.push_back(PlainAdd{t});
        break;
      case 1:
        ops.push_back(PlainMul{t});
        break;
      case 2:
        ops.push_back(PlainXor{t});
        break;
      default:
        ops.push_back(PlainSub{t});
        break;
    }
  }
  return per_object_ns([&] {
    int total = 0, i = 0;
    for (const auto& op : ops) {
      total += std::visit([i](const auto& o) { return o.apply(i); }, op);
      ++i;
    }
    return total;
  });
}

double vector_per_type_ns() {
  constexpr std::size_t kEach = kObjects / 4;
  const std::vector<PlainAdd> adds(kEach, PlainAdd{0});
  const std::vector<PlainMul> muls(kEach, PlainMul{1});
  const std::vector<PlainXor> xors(kEach, PlainXor{2});
  const std::vector<PlainSub> subs(kEach, PlainSub{3});
  return per_object_ns([&] {
    int total = 0, i = 0;
    const auto run = [&](const auto& ops) {
      for (const auto& op : ops) total += op.apply(i++);
    };
    run(adds);
    run(muls);
    run(xors);
    run(subs);
    return total;
  });
}

int main() {
  std::printf("one object, one call per element\n");
  std::printf("  inlined (plain class)       %6.2f ns\n", one_object_ns(PlainAdd{1}));
  std::printf("  direct call, not inlined    %6.2f ns\n", one_object_ns(NoInlineAdd{1}));
  std::printf("  virtual, through Op&        %6.2f ns\n", one_object_ns<Op>(Add(1)));
  std::printf("  virtual, through Add&       %6.2f ns\n", one_object_ns(Add(1)));
  std::printf("  final, through FinalAdd&    %6.2f ns\n", one_object_ns(FinalAdd(1)));

  std::printf("65,536 objects of 4 types\n");
  std::printf("  virtual, grouped by type    %6.2f ns\n", virtual_ns(false));
  std::printf("  virtual, shuffled           %6.2f ns\n", virtual_ns(true));
  std::printf("  std::variant, grouped       %6.2f ns\n", variant_ns(false));
  std::printf("  std::variant, shuffled      %6.2f ns\n", variant_ns(true));
  std::printf("  one vector per type         %6.2f ns\n", vector_per_type_ns());
}
