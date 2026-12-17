#include <pe-parse/parse.h>

int main() {
  char16_t text[] = u"A\u03a9";
  auto *buffer = peparse::makeBufferFromPointer(
      reinterpret_cast<std::uint8_t *>(text), sizeof text);
  if (!buffer)
    return 1;

  char16_t value = 0;
  const bool read = peparse::readChar16(buffer, sizeof(char16_t), value);
  peparse::deleteBuffer(buffer);
  return read && value == u'\u03a9' ? 0 : 2;
}
