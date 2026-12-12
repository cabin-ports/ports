/* Text diff and patch, three-way merge, and the binary delta formats, each
   against its exact output. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xdiff/xdiff.h>

static void *alloc_fn(void *priv, unsigned int size) {
  (void)priv;
  return malloc(size);
}

static void free_fn(void *priv, void *ptr) {
  (void)priv;
  free(ptr);
}

static void *realloc_fn(void *priv, void *ptr, unsigned int size) {
  (void)priv;
  return realloc(ptr, size);
}

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                              \
    }                                                                        \
  } while (0)

typedef struct {
  char data[8192];
  long len;
} sink_t;

static int sink_out(void *priv, mmbuffer_t *mb, int nbuf) {
  sink_t *s = (sink_t *)priv;
  int i;
  for (i = 0; i < nbuf; i++) {
    if (s->len + mb[i].size >= (long)sizeof s->data) return -1;
    memcpy(s->data + s->len, mb[i].ptr, (size_t)mb[i].size);
    s->len += mb[i].size;
  }
  s->data[s->len] = '\0';
  return 0;
}

static int mmf_out(void *priv, mmbuffer_t *mb, int nbuf) {
  return xdl_writem_mmfile((mmfile_t *)priv, mb, nbuf) < 0 ? -1 : 0;
}

static int load(mmfile_t *mf, const char *text, long size) {
  return xdl_init_mmfile(mf, 65536, XDL_MMF_ATOMIC) == 0 &&
         xdl_write_mmfile(mf, text, size) == size;
}

/* The contents of mf, which holds one block. */
static int equals(mmfile_t *mf, const char *text, long size) {
  long n;
  void *p = xdl_mmfile_first(mf, &n);
  return xdl_mmfile_size(mf) == size && n == size && memcmp(p, text, (size_t)size) == 0;
}

static int text_diff_patch(void) {
  static const char a[] = "a\nb\nc\n", b[] = "a\nB\nc\n";
  static const char want[] = "@@ -1,3 +1,3 @@\n a\n-b\n+B\n c\n";
  mmfile_t fa, fb, fp;
  xpparam_t xpp = {0};
  xdemitconf_t conf = {3};
  sink_t diff = {{0}, 0}, patched = {{0}, 0}, rej = {{0}, 0};
  xdemitcb_t ecb, pcb, rcb;

  ecb.priv = &diff; ecb.outf = sink_out;
  pcb.priv = &patched; pcb.outf = sink_out;
  rcb.priv = &rej; rcb.outf = sink_out;
  CHECK(load(&fa, a, 6) && load(&fb, b, 6));
  CHECK(xdl_diff(&fa, &fb, &xpp, &conf, &ecb) == 0);
  CHECK(diff.len == (long)strlen(want) && strcmp(diff.data, want) == 0);

  CHECK(load(&fp, diff.data, diff.len));
  CHECK(xdl_patch(&fa, &fp, XDL_PATCH_NORMAL, &pcb, &rcb) == 0);
  CHECK(strcmp(patched.data, b) == 0 && rej.len == 0);

  patched.len = 0;
  CHECK(xdl_patch(&fb, &fp, XDL_PATCH_REVERSE, &pcb, &rcb) == 0);
  CHECK(strcmp(patched.data, a) == 0 && rej.len == 0);

  xdl_free_mmfile(&fa); xdl_free_mmfile(&fb); xdl_free_mmfile(&fp);
  return 0;
}

static int merge(void) {
  /* The changes of the third file apply to the second where their context
     still matches. */
  static const char o[] = "1\n2\n3\n4\n5\n6\n7\n8\n9\n",
                    m1[] = "one\n2\n3\n4\n5\n6\n7\n8\n9\n",
                    m2[] = "1\n2\n3\n4\n5\n6\n7\n8\nnine\n";
  mmfile_t fo, f1, f2;
  sink_t out = {{0}, 0}, rej = {{0}, 0};
  xdemitcb_t ecb, rcb;

  ecb.priv = &out; ecb.outf = sink_out;
  rcb.priv = &rej; rcb.outf = sink_out;
  CHECK(load(&fo, o, sizeof o - 1) && load(&f1, m1, sizeof m1 - 1) &&
        load(&f2, m2, sizeof m2 - 1));
  CHECK(xdl_merge3(&fo, &f1, &f2, &ecb, &rcb) == 0);
  CHECK(strcmp(out.data, "one\n2\n3\n4\n5\n6\n7\n8\nnine\n") == 0 && rej.len == 0);
  xdl_free_mmfile(&fo); xdl_free_mmfile(&f1); xdl_free_mmfile(&f2);
  return 0;
}

enum { SIZE = 4096 };

static int binary_delta(int rabin) {
  static char base[SIZE], target[SIZE];
  mmfile_t fb, ft, delta, out;
  bdiffparam_t bdp = {16};
  xdemitcb_t dcb, ocb;
  int i;

  for (i = 0; i < SIZE; i++) base[i] = (char)((i * 131 + (i >> 5) * 7 + 3) & 0xff);
  memcpy(target, base, SIZE);
  target[2000] ^= 0x55;

  CHECK(xdl_init_mmfile(&fb, SIZE, XDL_MMF_ATOMIC) == 0);
  CHECK(xdl_write_mmfile(&fb, base, SIZE) == SIZE);
  CHECK(xdl_init_mmfile(&ft, SIZE, XDL_MMF_ATOMIC) == 0);
  CHECK(xdl_write_mmfile(&ft, target, SIZE) == SIZE);
  CHECK(xdl_init_mmfile(&delta, 65536, XDL_MMF_ATOMIC) == 0);
  dcb.priv = &delta; dcb.outf = mmf_out;
  CHECK((rabin ? xdl_rabdiff(&fb, &ft, &dcb) : xdl_bdiff(&fb, &ft, &bdp, &dcb)) == 0);
  CHECK(xdl_mmfile_size(&delta) > 0 && xdl_mmfile_size(&delta) < SIZE);
  CHECK(xdl_bdiff_tgsize(&delta) == SIZE);

  CHECK(xdl_init_mmfile(&out, SIZE, XDL_MMF_ATOMIC) == 0);
  ocb.priv = &out; ocb.outf = mmf_out;
  CHECK(xdl_bpatch(&fb, &delta, &ocb) == 0);
  CHECK(equals(&out, target, SIZE));

  xdl_free_mmfile(&fb); xdl_free_mmfile(&ft);
  xdl_free_mmfile(&delta); xdl_free_mmfile(&out);
  return 0;
}

int main(void) {
  memallocator_t malt;
  malt.priv = NULL;
  malt.malloc = alloc_fn;
  malt.free = free_fn;
  malt.realloc = realloc_fn;
  CHECK(xdl_set_allocator(&malt) == 0);

  if (text_diff_patch() || merge() || binary_delta(0) || binary_delta(1)) return 1;
  puts("ok");
  return 0;
}
