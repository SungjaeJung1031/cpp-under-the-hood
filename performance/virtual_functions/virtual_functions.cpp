// What a virtual function adds to an object, and which function a call reaches.
// The vptr checks read the object's first word: that's the Itanium C++ ABI (GCC, Clang on Linux).
#include <concepts>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

#include "check.hpp"
#include "ops.hpp"

// The first word of a polymorphic object: the address of its class's vtable.
template <class T>
std::uintptr_t vptr(const T& object) {
  static_assert(std::is_polymorphic_v<T>);
  std::uintptr_t p;
  std::memcpy(&p, static_cast<const void*>(&object), sizeof p);
  return p;
}

void layout() {
  static_assert(sizeof(PlainAdd) == 4);  // just the int
  static_assert(sizeof(Add) == 16);      // 8-byte vptr + int + padding
  static_assert(sizeof(CrtpAdd) == 4);   // an empty base costs nothing

  struct TenVirtuals {
    virtual ~TenVirtuals() = default;
    virtual void f1() {}
    virtual void f2() {}
    virtual void f3() {}
    virtual void f4() {}
    virtual void f5() {}
    virtual void f6() {}
    virtual void f7() {}
    virtual void f8() {}
    virtual void f9() {}
  };
  static_assert(sizeof(TenVirtuals) == 8);  // one vptr, however many functions

  const Add a(1), b(2);
  const Mul m(3);
  CHECK(vptr(a) == vptr(b));  // one vtable per class, shared by its objects
  CHECK(vptr(a) != vptr(m));
}

struct Left {
  virtual ~Left() = default;
  virtual int left() const { return 1; }
};
struct Right {
  virtual ~Right() = default;
  virtual int right() const { return 2; }
};
struct Both : Left, Right {
  int right() const override { return 20; }
};

void multiple_inheritance() {
  static_assert(sizeof(Both) == 16);  // one vptr per polymorphic base
  const Both both;
  const Right* r = &both;  // the conversion moves the pointer to the Right part
  CHECK(static_cast<const void*>(r) != static_cast<const void*>(&both));
  CHECK(r->right() == 20);  // the call still reaches Both
}

void dispatch() {
  const std::unique_ptr<Op> op = std::make_unique<Mul>(3);
  CHECK(op->apply(5) == 15);  // the object's type decides, not the pointer's

  const Add add(1);
  const Op& ref = add;
  CHECK(ref.apply(5) == 6);
}

// PITFALL: during a base constructor the object is still a Base, so its virtual calls stay there.
struct Base {
  std::string seen;
  Base() { seen = name(); }
  virtual ~Base() = default;
  virtual std::string name() const { return "Base"; }
};
struct Derived : Base {
  std::string name() const override { return "Derived"; }
};

void call_in_constructor() {
  const Derived d;
  CHECK(d.seen == "Base");
  CHECK(d.name() == "Derived");
}

// PITFALL: copying into a base object by value keeps only the base part, vptr included.
std::string by_value(Base b) { return b.name(); }

void slicing() {
  const Derived d;
  CHECK(by_value(d) == "Base");
}

// PITFALL: the body is chosen at run time, but default arguments come from the static type.
struct Logger {
  virtual ~Logger() = default;
  virtual int level(int l = 1) const { return l; }
};
struct Verbose : Logger {
  int level(int l = 2) const override { return 10 * l; }
};

void default_arguments() {
  const Verbose v;
  const Logger& l = v;
  CHECK(v.level() == 20);
  CHECK(l.level() == 10);  // Verbose's body with Logger's default
}

// Compile-time alternatives: CRTP, or a constrained template.
template <class T>
concept Applies = requires(const T& t, int x) {
  { t.apply(x) } -> std::same_as<int>;
};
constexpr int apply_twice(const Applies auto& op, int x) { return op.apply(op.apply(x)); }

void static_dispatch() {
  CHECK(CrtpAdd(3).apply_twice(1) == 7);
  CHECK(apply_twice(PlainMul{3}, 1) == 9);
  static_assert(!std::is_polymorphic_v<CrtpAdd>);
  static_assert(std::is_final_v<FinalAdd>);
}

int main() {
  layout();
  multiple_inheritance();
  dispatch();
  call_in_constructor();
  slicing();
  default_arguments();
  static_dispatch();
}
