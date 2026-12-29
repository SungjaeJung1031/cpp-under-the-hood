// Counts copies and moves to check what really happens.
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "check.hpp"

int copies = 0;
int moves = 0;
void reset() { copies = moves = 0; }

template <bool kNoexcept>
struct BasicTracer {
  BasicTracer() = default;
  BasicTracer(const BasicTracer&) { ++copies; }
  BasicTracer(BasicTracer&&) noexcept(kNoexcept) { ++moves; }
  BasicTracer& operator=(const BasicTracer&) {
    ++copies;
    return *this;
  }
  BasicTracer& operator=(BasicTracer&&) noexcept(kNoexcept) {
    ++moves;
    return *this;
  }
};
using T = BasicTracer<true>;
using ThrowingMove = BasicTracer<false>;

void move_is_a_cast() {
  reset();
  T a;
  [[maybe_unused]] T&& r = std::move(a);  // nothing happens
  CHECK(copies == 0 && moves == 0);
  [[maybe_unused]] T b = std::move(a);  // now the move constructor runs
  CHECK(copies == 0 && moves == 1);

  reset();
  const T c;
  [[maybe_unused]] T d = std::move(c);  // const T&& can't bind to T&&: copies
  CHECK(copies == 1 && moves == 0);
}

T take_and_forget(T&& t) { return T(t); }              // t is an lvalue in here: copy
T take_and_pass_on(T&& t) { return T(std::move(t)); }  // move

void named_rvalue_reference_is_an_lvalue() {
  reset();
  take_and_forget(T{});
  CHECK(copies == 1 && moves == 0);
  reset();
  take_and_pass_on(T{});
  CHECK(copies == 0 && moves == 1);
}

template <class E>
void grow() {
  std::vector<E> v(4);
  v.reserve(v.capacity() + 1);  // reallocates and transfers 4 elements
}

void vector_growth() {
  static_assert(std::is_nothrow_move_constructible_v<T>);
  static_assert(!std::is_nothrow_move_constructible_v<ThrowingMove>);
  reset();
  grow<T>();
  CHECK(copies == 0 && moves == 4);
  reset();
  grow<ThrowingMove>();
  CHECK(copies == 4 && moves == 0);
}

T make_prvalue() { return T{}; }
T make_named() {
  T t;
  return t;
}
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpessimizing-move"
T make_moved() {
  T t;
  return std::move(t);  // the mistake under test: disables NRVO
}
#pragma GCC diagnostic pop

void returning() {
  reset();
  [[maybe_unused]] T a = make_prvalue();
  CHECK(copies == 0 && moves == 0);  // guaranteed since C++17
  reset();
  [[maybe_unused]] T b = make_named();
  CHECK(copies == 0 && moves <= 1);  // 0 with NRVO, which GCC and Clang do
  reset();
  [[maybe_unused]] T c = make_moved();
  CHECK(copies == 0 && moves == 1);
}

struct Widget {
  T name;
  void set(T n) { name = std::move(n); }
};

void sink_parameter() {
  Widget w;
  T name;
  reset();
  w.set(name);
  CHECK(copies == 1 && moves == 1);
  reset();
  w.set(T{});
  CHECK(copies == 0 && moves == 1);
}

struct RuleOfZero {
  T member;
};
struct WithDestructor {
  T member;
  ~WithDestructor() {}
};

void destructor_removes_moves() {
  RuleOfZero a;
  WithDestructor c;
  reset();
  [[maybe_unused]] RuleOfZero b = std::move(a);
  CHECK(copies == 0 && moves == 1);
  reset();
  [[maybe_unused]] WithDestructor d = std::move(c);
  CHECK(copies == 1 && moves == 0);
}

void move_steals_the_buffer() {
  std::vector<std::string> v(1000, std::string(48, 'x'));
  const std::string* buffer = v.data();
  const std::vector<std::string> w = std::move(v);
  CHECK(w.data() == buffer);
}

int main() {
  move_is_a_cast();
  named_rvalue_reference_is_an_lvalue();
  vector_growth();
  returning();
  sink_parameter();
  destructor_removes_moves();
  move_steals_the_buffer();
}
