#include <exif.h>

#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char *what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    failures++;
  }
}

using Bytes = std::vector<unsigned char>;

void put16(Bytes &b, unsigned v, bool intel) {
  if (intel) {
    b.push_back(v & 0xFF);
    b.push_back(v >> 8);
  } else {
    b.push_back(v >> 8);
    b.push_back(v & 0xFF);
  }
}

void put32(Bytes &b, unsigned v, bool intel) {
  if (intel) {
    put16(b, v & 0xFFFF, true);
    put16(b, v >> 16, true);
  } else {
    put16(b, v >> 16, false);
    put16(b, v & 0xFFFF, false);
  }
}

// "Exif\0\0", a TIFF header and an IFD0 holding Make = "Cabin" (ASCII, stored
// out of line) and Orientation = 6 (SHORT, stored inline).
Bytes exif_segment(bool intel) {
  Bytes b = {'E', 'x', 'i', 'f', 0, 0};
  b.push_back(intel ? 'I' : 'M');
  b.push_back(intel ? 'I' : 'M');
  put16(b, 0x2a, intel);
  put32(b, 8, intel);  // IFD0 follows the TIFF header
  put16(b, 2, intel);  // two entries
  put16(b, 0x10F, intel);
  put16(b, 2, intel);
  put32(b, 6, intel);
  put32(b, 38, intel);  // "Cabin\0" sits after the IFD, at TIFF offset 38
  put16(b, 0x112, intel);
  put16(b, 3, intel);
  put32(b, 1, intel);
  put16(b, 6, intel);
  put16(b, 0, intel);
  put32(b, 0, intel);  // no next IFD
  for (char c : std::string("Cabin", 6)) b.push_back(c);
  return b;
}

Bytes jpeg_with(const Bytes &segment) {
  Bytes b = {0xFF, 0xD8, 0xFF, 0xE1};
  put16(b, 2 + segment.size(), false);
  b.insert(b.end(), segment.begin(), segment.end());
  b.push_back(0xFF);
  b.push_back(0xD9);
  return b;
}

void check_info(const easyexif::EXIFInfo &info, int intel, const char *what) {
  check(info.ByteAlign == intel, what);
  check(info.Make == "Cabin", what);
  check(info.Orientation == 6, what);
  check(info.Model.empty() && info.BitsPerSample == 0, what);
}

}  // namespace

int main() {
  for (int intel = 0; intel <= 1; intel++) {
    Bytes seg = exif_segment(intel);
    easyexif::EXIFInfo info;
    check(info.parseFromEXIFSegment(seg.data(), seg.size()) ==
              PARSE_EXIF_SUCCESS,
          "segment parses");
    check_info(info, intel, "segment fields");

    Bytes jpeg = jpeg_with(seg);
    easyexif::EXIFInfo from_jpeg;
    check(from_jpeg.parseFrom(jpeg.data(), jpeg.size()) == PARSE_EXIF_SUCCESS,
          "jpeg parses");
    check_info(from_jpeg, intel, "jpeg fields");

    easyexif::EXIFInfo from_string;
    check(from_string.parseFrom(std::string(jpeg.begin(), jpeg.end())) ==
              PARSE_EXIF_SUCCESS,
          "string overload parses");
    check_info(from_string, intel, "string overload fields");

    // Cameras pad JPEGs with zero bytes after the end marker.
    jpeg.insert(jpeg.end(), 8, 0);
    easyexif::EXIFInfo padded;
    check(padded.parseFrom(jpeg.data(), jpeg.size()) == PARSE_EXIF_SUCCESS,
          "padded jpeg parses");
    check_info(padded, intel, "padded jpeg fields");
  }

  const std::string text = "not a jpeg at all";
  easyexif::EXIFInfo info;
  check(info.parseFrom(text) == PARSE_EXIF_ERROR_NO_JPEG, "non-jpeg rejected");

  Bytes no_exif = {0xFF, 0xD8, 0xFF, 0xD9};
  check(info.parseFrom(no_exif.data(), no_exif.size()) ==
            PARSE_EXIF_ERROR_NO_EXIF,
        "jpeg without segment rejected");

  Bytes seg = exif_segment(true);
  seg[6] = 'X';
  check(info.parseFromEXIFSegment(seg.data(), seg.size()) ==
            PARSE_EXIF_ERROR_UNKNOWN_BYTEALIGN,
        "unknown byte alignment rejected");
  seg = exif_segment(true);
  seg[8] = 0;
  check(info.parseFromEXIFSegment(seg.data(), seg.size()) ==
            PARSE_EXIF_ERROR_CORRUPT,
        "bad TIFF magic rejected");
  seg[0] = 'e';
  check(info.parseFromEXIFSegment(seg.data(), seg.size()) ==
            PARSE_EXIF_ERROR_NO_EXIF,
        "missing Exif header rejected");

  info.clear();
  check(info.Make.empty() && info.Orientation == 0, "clear resets fields");

  if (failures == 0) std::puts("ok");
  return failures == 0 ? 0 : 1;
}
