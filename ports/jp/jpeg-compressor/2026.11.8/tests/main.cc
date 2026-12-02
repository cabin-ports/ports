#include <jpge.h>
#include <jpgd.h>

#include <cstdio>
#include <cstdlib>

static int failures;

static bool check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    ++failures;
  }
  return ok;
}

// Compresses, decodes and returns the largest per-sample error; -1 when a
// step failed.  The decoder's buffer is malloc'd (jpgd.cpp:60, 3196).
static int round_trip(const unsigned char* img, int w, int h, int comps,
                      jpge::params p, const char* what) {
  static unsigned char jpg[8192];
  int size = sizeof(jpg);
  if (!check(jpge::compress_image_to_jpeg_file_in_memory(jpg, size, w, h, comps, img, p), what) ||
      !check(size > 4 && jpg[0] == 0xFF && jpg[1] == 0xD8, "SOI marker") ||
      !check(jpg[size - 2] == 0xFF && jpg[size - 1] == 0xD9, "EOI marker"))
    return -1;
  int dw = 0, dh = 0, dc = 0;
  unsigned char* out = jpgd::decompress_jpeg_image_from_memory(jpg, size, &dw, &dh, &dc, comps);
  if (!check(out != nullptr, "decompress")) return -1;
  int worst = -1;
  if (check(dw == w && dh == h && dc == comps, "dimensions")) {
    worst = 0;
    for (int i = 0; i < w * h * comps; ++i) {
      int d = std::abs(int(out[i]) - int(img[i]));
      if (d > worst) worst = d;
    }
  }
  std::free(out);
  // A truncated stream (inside the headers) is rejected.
  out = jpgd::decompress_jpeg_image_from_memory(jpg, 100, &dw, &dh, &dc, comps);
  check(out == nullptr, "truncated buffer rejected");
  std::free(out);
  return worst;
}

int main() {
  const int w = 16, h = 16;

  // Flat grey: every DCT coefficient but DC is zero, so it round-trips exactly.
  unsigned char grey[w * h];
  for (unsigned char& v : grey) v = 128;
  jpge::params gp;
  gp.m_quality = 90;
  gp.m_subsampling = jpge::Y_ONLY;
  check(round_trip(grey, w, h, 1, gp, "grey compress") == 0, "grey pixels exactly 128");

  // Solid colour at quality 95, no chroma subsampling: only the RGB/YCbCr
  // rounding differs.
  unsigned char rgb[w * h * 3];
  for (int i = 0; i < w * h; ++i) {
    rgb[i * 3] = 200;
    rgb[i * 3 + 1] = 100;
    rgb[i * 3 + 2] = 50;
  }
  jpge::params cp;
  cp.m_quality = 95;
  cp.m_subsampling = jpge::H1V1;
  int worst = round_trip(rgb, w, h, 3, cp, "rgb compress");
  check(worst >= 0 && worst <= 3, "rgb within tolerance");

  // Smooth ramps exercise the AC coefficients; H2V2 also subsamples chroma.
  unsigned char ramp[w * h];
  for (int i = 0; i < w * h; ++i) ramp[i] = (unsigned char)((i % w) * 12 + 20);
  worst = round_trip(ramp, w, h, 1, gp, "ramp compress");
  check(worst >= 0 && worst <= 2, "ramp within tolerance");

  unsigned char grad[w * h * 3];
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      grad[(y * w + x) * 3] = (unsigned char)(x * 3 + 100);
      grad[(y * w + x) * 3 + 1] = (unsigned char)(y * 3 + 100);
      grad[(y * w + x) * 3 + 2] = (unsigned char)((x + y) * 2 + 100);
    }
  jpge::params hp;
  hp.m_quality = 95;
  hp.m_subsampling = jpge::H2V2;
  worst = round_trip(grad, w, h, 3, hp, "gradient compress");
  check(worst >= 0 && worst <= 12, "gradient within tolerance");

  return failures ? 1 : 0;
}
