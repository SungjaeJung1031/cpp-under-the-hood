// The fragmentation scenario seen from outside: RSS growth at each stage, for any allocator.
#include <unistd.h>

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>

long rss_pages() {
  long total = 0, resident = 0;
  if (std::FILE* f = std::fopen("/proc/self/statm", "r")) {
    if (std::fscanf(f, "%ld %ld", &total, &resident) != 2) resident = 0;
    std::fclose(f);
  }
  return resident;
}

void* touched(std::size_t size) {
  void* p = std::malloc(size);
  std::memset(p, 1, size);
  return p;
}

int main() {
  constexpr int kN = 100'000;
  // Pointer tables in static storage, touched up front, so only the blocks move RSS.
  static void* blocks[kN];
  static void* bigger[kN / 4];
  std::memset(blocks, 1, sizeof(blocks));
  std::memset(bigger, 1, sizeof(bigger));

  std::printf("%-28s %s\n", "stage", "RSS growth");
  const long base = rss_pages();
  const auto report = [&](const char* stage) {
    const double mib =
        static_cast<double>((rss_pages() - base) * sysconf(_SC_PAGESIZE)) / (1 << 20);
    std::printf("%-28s %+.0f MB\n", stage, mib);
  };

  for (auto& p : blocks) p = touched(512);
  report("100,000 x 512 B allocated");
  for (int i = 0; i < kN; i += 2) std::free(blocks[i]);
  report("every other one freed");
  for (auto& p : bigger) p = touched(1000);
  report("25,000 x 1000 B allocated");
  for (int i = 1; i < kN; i += 2) std::free(blocks[i]);
  for (void* p : bigger) std::free(p);
  report("everything freed");
}
