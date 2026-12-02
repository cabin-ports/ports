#include <stdio.h>
#include <string.h>

#include "gif_load.h"

/* 1x1 GIF89a: palette {red, blue}, graphics control (delay 7, transparent
 * index 1), one pixel of palette index 1. */
static const unsigned char kGif[43] = {
    'G', 'I', 'F', '8', '9', 'a', 1, 0, 1, 0, 0x80, 0, 0, 255, 0, 0, 0, 0, 255,
    0x21, 0xF9, 4, 0x01, 7, 0, 1, 0, 0x2C, 0, 0, 0, 0, 1, 0, 1, 0, 0, 2, 2,
    0x4C, 0x01, 0, 0x3B};

struct Seen {
  int calls;
  long xdim, ydim, clrs, tran, intr, mode, frxd, fryd, frxo, fryo, time, ifrm,
      nfrm;
  int r, g, b, red_first;
  int pixel;
};

static void writer(void *anim, struct GIF_WHDR *w) {
  struct Seen *s = (struct Seen *)anim;
  s->calls++;
  s->xdim = w->xdim;
  s->ydim = w->ydim;
  s->clrs = w->clrs;
  s->tran = w->tran;
  s->intr = w->intr;
  s->mode = w->mode;
  s->frxd = w->frxd;
  s->fryd = w->fryd;
  s->frxo = w->frxo;
  s->fryo = w->fryo;
  s->time = w->time;
  s->ifrm = w->ifrm;
  s->nfrm = w->nfrm;
  s->pixel = w->bptr[0];
  s->r = w->cpal[1].R;
  s->g = w->cpal[1].G;
  s->b = w->cpal[1].B;
  s->red_first = w->cpal[0].R == 255 && w->cpal[0].G == 0 && w->cpal[0].B == 0;
}

#define CHECK(c)                                          \
  do {                                                    \
    if (!(c)) {                                           \
      printf("FAIL line %d: %s\n", __LINE__, #c);         \
      return 1;                                           \
    }                                                     \
  } while (0)

int main(void) {
  unsigned char buf[sizeof kGif];
  struct Seen s;
  long n;

  memset(&s, 0, sizeof s);
  memcpy(buf, kGif, sizeof buf);
  n = GIF_Load(buf, (long)sizeof buf, writer, 0, &s, 0L);
  CHECK(n == 1);
  CHECK(s.calls == 1);
  CHECK(s.xdim == 1 && s.ydim == 1);
  CHECK(s.frxd == 1 && s.fryd == 1 && s.frxo == 0 && s.fryo == 0);
  CHECK(s.clrs == 2 && s.red_first);
  CHECK(s.r == 0 && s.g == 0 && s.b == 255);
  CHECK(s.pixel == 1);
  CHECK(s.tran == 1 && s.time == 7);
  CHECK(s.intr == 0 && s.mode == GIF_NONE);
  CHECK(s.ifrm == 0 && s.nfrm == 1);

  /* A broken signature is rejected before any frame is written. */
  memset(&s, 0, sizeof s);
  memcpy(buf, kGif, sizeof buf);
  buf[0] = 'X';
  n = GIF_Load(buf, (long)sizeof buf, writer, 0, &s, 0L);
  CHECK(n == 0);
  CHECK(s.calls == 0);

  puts("gif_load OK");
  return 0;
}
