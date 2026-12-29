// Counts cache lines instead of nanoseconds, so the claims hold on any machine.
#include <cstddef>
#include <cstdint>
#include <list>

#include "check.hpp"
#include "particle.hpp"

constexpr std::size_t kLine = 64;

// Counts how often a walk moves to a different cache line than the previous access.
class LineCounter {
 public:
  void touch(const void* p) {
    const auto line = reinterpret_cast<std::uintptr_t>(p) / kLine;
    if (line != last_) ++changes_;
    last_ = line;
  }
  std::size_t changes() const { return changes_; }

 private:
  std::uintptr_t last_ = 0;
  std::size_t changes_ = 0;
};

constexpr std::size_t kN = 512;
alignas(kLine) int g_matrix[kN * kN];

constexpr std::size_t kParticles = 65'536;
alignas(kLine) Particle g_aos[kParticles];
alignas(kLine) float g_xs[kParticles];

int main() {
  LineCounter by_row, by_column;
  for (std::size_t i = 0; i < kN; ++i)
    for (std::size_t j = 0; j < kN; ++j) by_row.touch(&g_matrix[i * kN + j]);
  for (std::size_t j = 0; j < kN; ++j)
    for (std::size_t i = 0; i < kN; ++i) by_column.touch(&g_matrix[i * kN + j]);
  CHECK(by_row.changes() == kN * kN / 16);  // once per 16 ints
  CHECK(by_column.changes() == kN * kN);    // on every access

  LineCounter aos, soa;
  for (const Particle& p : g_aos) aos.touch(&p.x);
  for (const float& x : g_xs) soa.touch(&x);
  CHECK(aos.changes() == 32'768);  // 2 useful floats per line
  CHECK(soa.changes() == 4'096);   // 16 useful floats per line

  // list::sort relinks nodes; the elements stay at the same addresses.
  std::list<int> l{3, 1, 2};
  const int* three = &l.front();
  l.sort();
  CHECK(&l.back() == three && l.back() == 3);
}
