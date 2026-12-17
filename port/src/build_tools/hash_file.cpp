// Build helper: prints the SDK's 128-bit XXH3 digest (rex::hash_file) of each
// file given, one per line. Used by tools/graphics/native_graphics_apt.py when
// the Python xxhash module is not installed (same digest as
// xxhash.xxh3_128_hexdigest).
#include <cstdio>

#include <rex/hash.h>

int main(int argc, char** argv) {
  for (int i = 1; i < argc; ++i) {
    const std::string digest = rex::hash_file(argv[i]);
    if (digest.empty()) return 1;
    std::printf("%s\n", digest.c_str());
  }
  return 0;
}
