#include <tiffio.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      fprintf(stderr, "line %d, codec %d: %s\n", __LINE__, codec, #condition); \
      return 1;                                                                \
    }                                                                          \
  } while (0)

enum { width = 64, height = 48 };

static const char path[] = "cabin-libtiff-test.tif";

static uint8_t sample(uint32_t x, uint32_t y, int channel) {
  return (uint8_t)(x * 2 + y + (uint32_t)channel * 40);
}

/* Writes a color image to a file and reads it back, in rows and as RGBA.  No
 * sample may differ by more than `tolerance`. */
static int color(int codec, int tolerance) {
  uint8_t row[width * 3];
  uint32_t x, y;
  uint32_t *rgba;
  int c;
  TIFF *tiff = TIFFOpen(path, "w");
  CHECK(tiff != NULL);
  CHECK(TIFFSetField(tiff, TIFFTAG_IMAGEWIDTH, (uint32_t)width));
  CHECK(TIFFSetField(tiff, TIFFTAG_IMAGELENGTH, (uint32_t)height));
  CHECK(TIFFSetField(tiff, TIFFTAG_BITSPERSAMPLE, 8));
  CHECK(TIFFSetField(tiff, TIFFTAG_SAMPLESPERPIXEL, 3));
  CHECK(TIFFSetField(tiff, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG));
  CHECK(TIFFSetField(tiff, TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_RGB));
  CHECK(TIFFSetField(tiff, TIFFTAG_COMPRESSION, codec));
  CHECK(TIFFSetField(tiff, TIFFTAG_ROWSPERSTRIP, 16));
  if (codec == COMPRESSION_WEBP)
    CHECK(TIFFSetField(tiff, TIFFTAG_WEBP_LOSSLESS, 1));
  if (codec == COMPRESSION_JPEG)
    CHECK(TIFFSetField(tiff, TIFFTAG_JPEGQUALITY, 100));
  if (codec == COMPRESSION_LZW || codec == COMPRESSION_ZSTD)
    CHECK(TIFFSetField(tiff, TIFFTAG_PREDICTOR, PREDICTOR_HORIZONTAL));
  if (codec == COMPRESSION_PIXARLOG)
    CHECK(TIFFSetField(tiff, TIFFTAG_PIXARLOGDATAFMT, PIXARLOGDATAFMT_8BIT));
  for (y = 0; y < height; ++y) {
    for (x = 0; x < width; ++x)
      for (c = 0; c < 3; ++c)
        row[x * 3 + (uint32_t)c] = sample(x, y, c);
    CHECK(TIFFWriteScanline(tiff, row, y, 0) == 1);
  }
  TIFFClose(tiff);

  tiff = TIFFOpen(path, "r");
  CHECK(tiff != NULL);
  for (y = 0; y < height; ++y) {
    CHECK(TIFFReadScanline(tiff, row, y, 0) == 1);
    for (x = 0; x < width; ++x)
      for (c = 0; c < 3; ++c)
        CHECK(abs(row[x * 3 + (uint32_t)c] - sample(x, y, c)) <= tolerance);
  }
  rgba = malloc(width * height * sizeof(uint32_t));
  CHECK(rgba != NULL);
  CHECK(TIFFReadRGBAImageOriented(tiff, width, height, rgba,
                                  ORIENTATION_TOPLEFT, 1));
  CHECK(abs((int)TIFFGetG(rgba[5 * width + 7]) - sample(7, 5, 1)) <= tolerance);
  CHECK(TIFFGetA(rgba[5 * width + 7]) == 255);
  free(rgba);
  TIFFClose(tiff);
  return 0;
}

/* The logarithms of luminances, which are stored as they are. */
static int luminance(int codec) {
  int16_t row[width];
  int x;
  uint32_t y;
  TIFF *tiff = TIFFOpen(path, "w");
  CHECK(tiff != NULL);
  CHECK(TIFFSetField(tiff, TIFFTAG_IMAGEWIDTH, (uint32_t)width));
  CHECK(TIFFSetField(tiff, TIFFTAG_IMAGELENGTH, (uint32_t)height));
  CHECK(TIFFSetField(tiff, TIFFTAG_BITSPERSAMPLE, 16));
  CHECK(TIFFSetField(tiff, TIFFTAG_SAMPLESPERPIXEL, 1));
  CHECK(TIFFSetField(tiff, TIFFTAG_SAMPLEFORMAT, SAMPLEFORMAT_INT));
  CHECK(TIFFSetField(tiff, TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_LOGL));
  CHECK(TIFFSetField(tiff, TIFFTAG_COMPRESSION, codec));
  CHECK(TIFFSetField(tiff, TIFFTAG_SGILOGDATAFMT, SGILOGDATAFMT_16BIT));
  for (y = 0; y < height; ++y) {
    for (x = 0; x < width; ++x)
      row[x] = (int16_t)(16000 + x * 7 + (int)y * 300);
    CHECK(TIFFWriteScanline(tiff, row, y, 0) == 1);
  }
  TIFFClose(tiff);

  tiff = TIFFOpen(path, "r");
  CHECK(tiff != NULL);
  CHECK(TIFFSetField(tiff, TIFFTAG_SGILOGDATAFMT, SGILOGDATAFMT_16BIT));
  for (y = 0; y < height; ++y) {
    CHECK(TIFFReadScanline(tiff, row, y, 0) == 1);
    for (x = 0; x < width; ++x)
      CHECK(row[x] == 16000 + x * 7 + (int)y * 300);
  }
  TIFFClose(tiff);
  return 0;
}

static int black_and_white(int codec) {
  uint8_t row[width / 8];
  uint32_t x, y;
  TIFF *tiff = TIFFOpen(path, "w");
  CHECK(tiff != NULL);
  CHECK(TIFFSetField(tiff, TIFFTAG_IMAGEWIDTH, (uint32_t)width));
  CHECK(TIFFSetField(tiff, TIFFTAG_IMAGELENGTH, (uint32_t)height));
  CHECK(TIFFSetField(tiff, TIFFTAG_BITSPERSAMPLE, 1));
  CHECK(TIFFSetField(tiff, TIFFTAG_SAMPLESPERPIXEL, 1));
  CHECK(TIFFSetField(tiff, TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_MINISWHITE));
  CHECK(TIFFSetField(tiff, TIFFTAG_COMPRESSION, codec));
  for (y = 0; y < height; ++y) {
    for (x = 0; x < sizeof(row); ++x)
      row[x] = (uint8_t)(y * 37 + x * 11);
    CHECK(TIFFWriteScanline(tiff, row, y, 0) == 1);
  }
  TIFFClose(tiff);

  tiff = TIFFOpen(path, "r");
  CHECK(tiff != NULL);
  for (y = 0; y < height; ++y) {
    CHECK(TIFFReadScanline(tiff, row, y, 0) == 1);
    for (x = 0; x < sizeof(row); ++x)
      CHECK(row[x] == (uint8_t)(y * 37 + x * 11));
  }
  TIFFClose(tiff);
  return 0;
}

int main(void) {
  static const int exact[] = {COMPRESSION_NONE,          COMPRESSION_LZW,
                              COMPRESSION_PACKBITS,      COMPRESSION_DEFLATE,
                              COMPRESSION_ADOBE_DEFLATE, COMPRESSION_ZSTD,
                              COMPRESSION_LERC,          COMPRESSION_WEBP};
  static const int fax[] = {COMPRESSION_CCITTRLE, COMPRESSION_CCITTFAX3,
                            COMPRESSION_CCITTFAX4};
  static const int read_only[] = {COMPRESSION_OJPEG, COMPRESSION_THUNDERSCAN,
                                  COMPRESSION_NEXT};
  int codec = 0;
  size_t i;
  CHECK(strstr(TIFFGetVersion(), "Version 4.7.2") != NULL);
  for (i = 0; i < sizeof(exact) / sizeof(*exact); ++i)
    if (color(exact[i], 0))
      return 1;
  if (color(COMPRESSION_JPEG, 6) || color(COMPRESSION_PIXARLOG, 1) ||
      luminance(COMPRESSION_SGILOG))
    return 1;
  for (i = 0; i < sizeof(fax) / sizeof(*fax); ++i)
    if (black_and_white(fax[i]))
      return 1;
  for (i = 0; i < sizeof(read_only) / sizeof(*read_only); ++i) {
    codec = read_only[i];
    CHECK(TIFFIsCODECConfigured((uint16_t)codec));
  }
  CHECK(remove(path) == 0);
  return 0;
}
