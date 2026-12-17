#include <pe-parse/parse.h>

int main() {
  std::uint8_t bytes[] = {'a', 'b', 'c'};
  auto *buffer = peparse::makeBufferFromPointer(bytes, sizeof bytes);
  if (!buffer)
    return 1;

  std::uint8_t byte = 0;
  const bool read = peparse::readByte(buffer, 1, byte) && byte == 'b';
  const bool rejected = !peparse::readByte(buffer, sizeof bytes, byte) &&
                        peparse::GetPEErr() == peparse::PEERR_ADDRESS;
  peparse::deleteBuffer(buffer);
  if (!read)
    return 2;
  if (!rejected)
    return 3;

#ifndef _MSC_VER
  if (peparse::from_utf16(u"A\u03a9") != "A\xce\xa9")
    return 4;
#endif
}
