/* C++ consumer test through dmtx.h's extern "C" guard: encode a string to a Data Matrix image, decode that image,
   and compare, after upstream's simple_test. */
#include <dmtx.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

static int failures = 0;

static void check(int ok, const char *what, int line)
{
  if (!ok) {
    fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
    ++failures;
  }
}
#define CHECK(cond) check((cond) ? 1 : 0, #cond, __LINE__)

int main(void)
{
  unsigned char str[] = "30Q324343430794<OQQ";
  size_t len = sizeof str - 1;
  size_t width, height, bpp, size;
  unsigned char *pxl;
  DmtxEncode *enc;
  DmtxImage *img;
  DmtxDecode *dec;
  DmtxRegion *reg;
  DmtxMessage *msg;

  CHECK(strcmp(dmtxVersion(), "0.7.8") == 0);
  CHECK(dmtxHasReaderProgramming() == DmtxFalse);

  /* dmtxTimeAdd keeps microseconds where gettimeofday is used (autotools'
     HAVE_GETTIMEOFDAY); the whole-second fallback rounds a sub-second
     timeout up to one second.  MinGW matches neither backend and keeps
     whole seconds. */
#ifndef __MINGW32__
  {
    DmtxTime t0 = {10, 0}, t1 = {10, 999999}, r;
    r = dmtxTimeAdd(t0, 500);
    CHECK(r.sec == 10 && r.usec == 500000);
    r = dmtxTimeAdd(t1, 1);
    CHECK(r.sec == 11 && r.usec == 999);
  }
#endif

  enc = dmtxEncodeCreate();
  CHECK(enc != NULL);
  if (enc == NULL) return 1;
  CHECK(dmtxEncodeDataMatrix(enc, (int)len, str) == DmtxPass);

  /* 12 codewords fit a 16x16 symbol: 2 * 10 margin + 16 * 5 module pixels. */
  width = dmtxImageGetProp(enc->image, DmtxPropWidth);
  height = dmtxImageGetProp(enc->image, DmtxPropHeight);
  bpp = dmtxImageGetProp(enc->image, DmtxPropBytesPerPixel);
  CHECK(width == 100);
  CHECK(height == 100);
  CHECK(bpp == 3);

  size = width * height * bpp;
  pxl = static_cast<unsigned char *>(malloc(size));
  CHECK(pxl != NULL);
  if (pxl == NULL) return 1;
  memcpy(pxl, enc->image->pxl, size);
  dmtxEncodeDestroy(&enc);

  img = dmtxImageCreate(pxl, (int)width, (int)height, DmtxPack24bppRGB);
  CHECK(img != NULL);
  dec = dmtxDecodeCreate(img, 1);
  CHECK(dec != NULL);
  reg = dmtxRegionFindNext(dec, NULL);
  CHECK(reg != NULL);
  if (reg != NULL) {
    msg = dmtxDecodeMatrixRegion(dec, reg, DmtxUndefined);
    CHECK(msg != NULL);
    if (msg != NULL) {
      CHECK((size_t)msg->outputIdx == len);
      CHECK(memcmp(msg->output, str, len) == 0);
      dmtxMessageDestroy(&msg);
    }
    dmtxRegionDestroy(&reg);
  }
  dmtxDecodeDestroy(&dec);
  dmtxImageDestroy(&img);
  free(pxl);

  return failures ? 1 : 0;
}
