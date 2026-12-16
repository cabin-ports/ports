#include <cip/CipString.h>
#include <cip/EPath.h>
#include <utils/Buffer.h>
#include <vendor/yaskawa/mp3300iec/Yaskawa_EPath.h>
#include <vendor/yaskawa/mp3300iec/Yaskawa_MessageRouter.h>
#include <vendor/yaskawa/mp3300iec/Yaskawa_MessageRouterRequest.h>

#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using eipScanner::cip::CipBaseString;
using eipScanner::Yaskawa_MessageRouter;
using eipScanner::cip::EPath;
using eipScanner::cip::Yaskawa_EPath;
using eipScanner::cip::Yaskawa_MessageRouterRequest;
using eipScanner::utils::Buffer;
using Bytes = std::vector<uint8_t>;

static int failures = 0;

static void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    ++failures;
  }
}

int main() {
  // CIP padded EPATH encoding, 8-bit and 16-bit segments (EPath.cpp:13-18).
  EPath path(0x05, 0x02, 0x01);
  check(path.packPaddedPath(true) == Bytes{0x20, 0x05, 0x24, 0x02, 0x30, 0x01},
        "8-bit packPaddedPath");
  check(path.packPaddedPath() == Bytes{0x21, 0x00, 0x05, 0x00, 0x25, 0x00, 0x02,
                                       0x00, 0x31, 0x00, 0x01, 0x00},
        "16-bit packPaddedPath");
  check(path.getSizeInWords() == 6 && path.getSizeInWords(true) == 3,
        "getSizeInWords");
  check(path.toString() == "[classId=5 objectId=2 attributeId=1]", "toString");

  // A mixed 16-bit class and 8-bit instance segment decodes to class/instance.
  EPath expanded;
  expanded.expandPaddedPath(Bytes{0x21, 0x00, 0x05, 0x00, 0x24, 0x02});
  check(expanded == EPath(0x05, 0x02), "expandPaddedPath");
  check(expanded.getClassId() == 5 && expanded.getObjectId() == 2 &&
            expanded.getAttributeId() == 0,
        "expanded ids");

  // CIP data is little-endian, appended in insertion order.
  Buffer words;
  words << static_cast<uint16_t>(0x100) << static_cast<uint16_t>(0x0302);
  check(words.data() == Bytes{0, 1, 2, 3}, "Buffer uint16 order");
  uint16_t first = 0, second = 0;
  words >> first >> second;
  check(first == 0x100 && second == 0x0302 && words.empty() && words.isValid(),
        "Buffer uint16 read back");

  // SHORT_STRING: a one-byte length followed by the characters.
  CipBaseString<uint8_t> hello("Hello!");
  check(hello.toStdString() == "Hello!", "CipBaseString toStdString");
  check(hello.getLength() == 6, "CipBaseString getLength");
  check(hello.getData() == Bytes{'H', 'e', 'l', 'l', 'o', '!'},
        "CipBaseString getData");
  Buffer encoded;
  CipBaseString<uint8_t> decoded;
  encoded << hello >> decoded;
  check(encoded.data() == Bytes{6, 'H', 'e', 'l', 'l', 'o', '!'},
        "CipBaseString encoding");
  check(decoded.toStdString() == "Hello!" && decoded.getLength() == 6,
        "CipBaseString round trip");

  CipBaseString<uint8_t> empty("");
  check(empty.toStdString().empty() && empty.getLength() == 0 &&
            empty.getData().empty(),
        "empty CipBaseString");

  // Yaskawa MP3300iec vendor sources: 8-bit path encoding, size in words.
  Yaskawa_EPath ypath(0x05, 0x02, 0x01);
  check(ypath.packPaddedPath() == Bytes{0x20, 0x05, 0x24, 0x02, 0x30, 0x01} &&
            ypath.getSizeInWords() == 3,
        "Yaskawa_EPath packPaddedPath");
  check(ypath.toString() == "[classId=5 objectId=2 attributeId=1]",
        "Yaskawa_EPath toString");
  check(Yaskawa_EPath(0x05).packPaddedPath() == Bytes{0x20, 0x05} &&
            Yaskawa_EPath(0x05, 0x02).getSizeInWords() == 2,
        "Yaskawa_EPath shorter paths");
  Yaskawa_EPath yexpanded;
  yexpanded.expandPaddedPath(Bytes{0x20, 0x05, 0x24, 0x02});
  check(yexpanded == Yaskawa_EPath(0x05, 0x02), "Yaskawa_EPath expand");
  check(!(yexpanded == ypath), "Yaskawa_EPath inequality");
  Yaskawa_MessageRouterRequest yreq(0x0E, ypath, Bytes{0xAA, 0xBB});
  check(yreq.pack() ==
            Bytes{0x0E, 0x03, 0x20, 0x05, 0x24, 0x02, 0x30, 0x01, 0xAA, 0xBB},
        "Yaskawa_MessageRouterRequest pack");
  check(std::make_shared<Yaskawa_MessageRouter>() != nullptr,
        "Yaskawa_MessageRouter construct");

  if (failures != 0) {
    return 1;
  }
  std::puts("eipscanner: all checks passed");
  return 0;
}
