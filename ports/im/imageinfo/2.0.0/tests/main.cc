#include "imageinfo.hpp"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void check(bool ok, const char *what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    ++failures;
  }
}

template <size_t N>
imageinfo::ImageInfo parse(const unsigned char (&bytes)[N]) {
  return imageinfo::parse<imageinfo::RawDataReader>(
      imageinfo::RawData(bytes, N));
}

} // namespace

int main() {
  // PNG signature, IHDR length and type, then width 300 and height 200.
  const unsigned char png[24] = {0x89, 'P',  'N',  'G',  '\r', '\n', 0x1a, '\n',
                                 0,    0,    0,    13,   'I',  'H',  'D',  'R',
                                 0,    0,    0x01, 0x2c, 0,    0,    0x00, 0xc8};
  auto p = parse(png);
  check(p.ok(), "png ok");
  check(p.format() == imageinfo::kFormatPng, "png format");
  check(std::strcmp(p.ext(), "png") == 0, "png ext");
  check(std::strcmp(p.mimetype(), "image/png") == 0, "png mimetype");
  check(p.size().width == 300 && p.size().height == 200, "png size");

  // BMP header with width 7 and a negative (top-down) height of -5.
  const unsigned char bmp[26] = {'B', 'M', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                 0,   0,   0, 0, 0, 7, 0, 0, 0, 0xfb, 0xff,
                                 0xff, 0xff};
  auto b = parse(bmp);
  check(b.ok(), "bmp ok");
  check(b.format() == imageinfo::kFormatBmp, "bmp format");
  check(b.size().width == 7 && b.size().height == 5, "bmp size");

  const unsigned char zeros[8] = {0};
  auto z = parse(zeros);
  check(!z.ok(), "zeros not ok");
  check(z.error() == imageinfo::kUnrecognizedFormat, "zeros error");

  return failures == 0 ? 0 : 1;
}
