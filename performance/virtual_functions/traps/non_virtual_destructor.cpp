// TRAP: undefined behavior on purpose. Base has no virtual destructor, so deleting a Derived
// through a Base* never runs ~Derived. ASan reports new-delete-type-mismatch (GCC) or a leak of
// the vector's buffer (Clang).
#include <vector>

#pragma GCC diagnostic ignored "-Wdelete-non-virtual-dtor"  // -Wall catches this bug

struct Base {
  virtual int size() const = 0;  // virtual functions, but no virtual destructor
};
struct Derived : Base {
  std::vector<int> data = std::vector<int>(1000);
  int size() const override { return static_cast<int>(data.size()); }
};

int main() {
  Base* p = new Derived;
  const int n = p->size();
  delete p;
  return n == 1000 ? 0 : 1;
}
