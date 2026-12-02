// Encodes opaque black and white 4x4 images as RGB8, a 5x3 image as RGBA8 on
// two threads, and an out-of-range effort level.
#include <Etc.h>
#include <EtcImage.h>

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

bool ok = true;

void check(bool pass, const char* what) {
  if (!pass) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    ok = false;
  }
}

std::vector<float> solid(unsigned w, unsigned h, float v) {
  std::vector<float> px;
  for (unsigned i = 0; i < w * h; ++i) {
    px.insert(px.end(), {v, v, v, 1.0f});
  }
  return px;
}

}  // namespace

int main() {
  std::vector<float> black = solid(4, 4, 0.0f);
  std::vector<float> white = solid(4, 4, 1.0f);

  Etc::Image img(black.data(), 4, 4, Etc::ErrorMetric::RGBA);
  check(img.Encode(Etc::Image::Format::RGB8, Etc::ErrorMetric::RGBA,
                   ETCCOMP_DEFAULT_EFFORT_LEVEL, 1, 1) ==
            Etc::Image::SUCCESS,
        "black encodes without a warning");
  check(img.GetExtendedWidth() == 4 && img.GetExtendedHeight() == 4,
        "4x4 needs no padding");
  check(img.GetNumberOfBlocks() == 1, "one block");
  check(img.GetEncodingBitsBytes() == 8, "RGB8 block is 8 bytes");
  check(img.GetError() == 0.0f, "black is exactly representable");

  Etc::Image whiteImg(white.data(), 4, 4, Etc::ErrorMetric::RGBA);
  whiteImg.Encode(Etc::Image::Format::RGB8, Etc::ErrorMetric::RGBA,
                  ETCCOMP_DEFAULT_EFFORT_LEVEL, 1, 1);
  check(std::memcmp(img.GetEncodingBits(), whiteImg.GetEncodingBits(), 8) != 0,
        "black and white encode differently");
  delete[] img.GetEncodingBits();
  delete[] whiteImg.GetEncodingBits();

  std::vector<float> small = solid(5, 3, 0.5f);
  unsigned char* bits = nullptr;
  unsigned bytes = 0, w = 0, h = 0;
  int ms = 0;
  Etc::Encode(small.data(), 5, 3, Etc::Image::Format::RGBA8,
              Etc::ErrorMetric::RGBA, 40.0f, 2, 2, &bits, &bytes, &w, &h, &ms);
  check(w == 8 && h == 4, "5x3 pads to 8x4");
  check(bytes == 32, "two RGBA8 blocks are 32 bytes");
  check(bits != nullptr, "encoding bits returned");
  delete[] bits;

  Etc::Image over(black.data(), 4, 4, Etc::ErrorMetric::RGBA);
  unsigned status = over.Encode(Etc::Image::Format::RGB8,
                                Etc::ErrorMetric::RGBA, 150.0f, 1, 1);
  check(status & Etc::Image::WARNING_EFFORT_OUT_OF_RANGE, "effort 150 warns");
  delete[] over.GetEncodingBits();

  return ok ? 0 : 1;
}
