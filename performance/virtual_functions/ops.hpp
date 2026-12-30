#pragma once
// The same small operations written with four kinds of dispatch.

// 1. Virtual: chosen at run time through the object's vtable pointer.
struct Op {
  virtual ~Op() = default;
  virtual int apply(int x) const = 0;
};
struct Add : Op {
  int k;
  explicit Add(int k) : k(k) {}
  int apply(int x) const override { return x + k; }
};
struct Mul : Op {
  int k;
  explicit Mul(int k) : k(k) {}
  int apply(int x) const override { return x * k; }
};
struct Xor : Op {
  int k;
  explicit Xor(int k) : k(k) {}
  int apply(int x) const override { return x ^ k; }
};
struct Sub : Op {
  int k;
  explicit Sub(int k) : k(k) {}
  int apply(int x) const override { return x - k; }
};

// 2. Virtual, but nothing can derive from it.
struct FinalAdd final : Op {
  int k;
  explicit FinalAdd(int k) : k(k) {}
  int apply(int x) const override { return x + k; }
};

// 3. Plain classes: no vtable. Also the alternatives of the std::variant version.
struct PlainAdd {
  int k;
  int apply(int x) const { return x + k; }
};
struct PlainMul {
  int k;
  int apply(int x) const { return x * k; }
};
struct PlainXor {
  int k;
  int apply(int x) const { return x ^ k; }
};
struct PlainSub {
  int k;
  int apply(int x) const { return x - k; }
};

// 4. CRTP: the base knows the derived type at compile time, so the call is direct.
template <class Derived>
struct OpBase {
  int apply_twice(int x) const {
    const auto& self = static_cast<const Derived&>(*this);
    return self.apply(self.apply(x));
  }
};
struct CrtpAdd : OpBase<CrtpAdd> {
  int k;
  explicit CrtpAdd(int k) : k(k) {}
  int apply(int x) const { return x + k; }
};
