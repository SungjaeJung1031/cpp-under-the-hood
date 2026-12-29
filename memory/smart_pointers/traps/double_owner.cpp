// TRAP: undefined behavior on purpose. Two control blocks for one object: it's deleted twice.
// Build with -fsanitize=address: "attempting double-free".
#include <memory>

int main() {
  int* raw = new int(42);
  std::shared_ptr<int> a(raw);
  std::shared_ptr<int> b(raw);  // second control block, also with a count of 1
}
