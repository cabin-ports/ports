#include <tiffio.h>
#include <tiffio.hxx>

#include <cstdio>
#include <memory>
#include <sstream>
#include <vector>

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition);             \
      return 1;                                                                \
    }                                                                          \
  } while (0)

using Tiff = std::unique_ptr<TIFF, decltype(&TIFFClose)>;

// Writes floating-point tiles to a stream and reads it back.
int main() {
  constexpr uint32_t size = 128, tile = 64;
  const auto sample = [](uint32_t x, uint32_t y) {
    return static_cast<float>(x) * 0.25f - static_cast<float>(y * y) / 3;
  };
  std::stringstream stream;
  std::vector<float> pixels(tile * tile);
  {
    std::ostream &out = stream;
    const Tiff tiff(TIFFStreamOpen("memory", &out), TIFFClose);
    CHECK(tiff);
    CHECK(TIFFSetField(tiff.get(), TIFFTAG_IMAGEWIDTH, size));
    CHECK(TIFFSetField(tiff.get(), TIFFTAG_IMAGELENGTH, size));
    CHECK(TIFFSetField(tiff.get(), TIFFTAG_TILEWIDTH, tile));
    CHECK(TIFFSetField(tiff.get(), TIFFTAG_TILELENGTH, tile));
    CHECK(TIFFSetField(tiff.get(), TIFFTAG_BITSPERSAMPLE, 32));
    CHECK(TIFFSetField(tiff.get(), TIFFTAG_SAMPLESPERPIXEL, 1));
    CHECK(TIFFSetField(tiff.get(), TIFFTAG_SAMPLEFORMAT, SAMPLEFORMAT_IEEEFP));
    CHECK(
        TIFFSetField(tiff.get(), TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_MINISBLACK));
    CHECK(TIFFSetField(tiff.get(), TIFFTAG_COMPRESSION,
                       COMPRESSION_ADOBE_DEFLATE));
    CHECK(TIFFSetField(tiff.get(), TIFFTAG_PREDICTOR, PREDICTOR_FLOATINGPOINT));
    for (uint32_t y = 0; y < size; y += tile)
      for (uint32_t x = 0; x < size; x += tile) {
        for (uint32_t i = 0; i < tile * tile; ++i)
          pixels[i] = sample(x + i % tile, y + i / tile);
        CHECK(TIFFWriteTile(tiff.get(), pixels.data(), x, y, 0, 0) > 0);
      }
  }

  std::istream &in = stream;
  const Tiff tiff(TIFFStreamOpen("memory", &in), TIFFClose);
  CHECK(tiff);
  CHECK(TIFFIsTiled(tiff.get()));
  CHECK(TIFFReadTile(tiff.get(), pixels.data(), 70, 5, 0, 0) ==
        static_cast<tmsize_t>(tile * tile * sizeof(float)));
  for (uint32_t i = 0; i < tile * tile; ++i)
    CHECK(pixels[i] == sample(tile + i % tile, i / tile));
  return 0;
}
