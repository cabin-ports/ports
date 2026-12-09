#include <xxhash.h>

int main() {
  if (XXH32(nullptr, 0, 0) != 0x02CC5D05u) return 1;
  if (XXH64(nullptr, 0, 0) != 0xEF46DB3751D8E999ULL) return 2;
  if (XXH3_64bits(nullptr, 0) != 0x2D06800538D394C2ULL) return 3;
  if (XXH32("abc", 3, 0) != 0x32D153FFu) return 4;
  if (XXH64("abc", 3, 0) != 0x44BC2CF5AD770999ULL) return 5;

  const char text[] = "The quick brown fox jumps over the lazy dog";
  const size_t len = sizeof(text) - 1;
  XXH64_state_t* st = XXH64_createState();
  if (!st) return 6;
  XXH64_reset(st, 0);
  XXH64_update(st, text, 10);
  XXH64_update(st, text + 10, len - 10);
  XXH64_hash_t streamed = XXH64_digest(st);
  XXH64_freeState(st);
  if (streamed != XXH64(text, len, 0)) return 7;
  return 0;
}
