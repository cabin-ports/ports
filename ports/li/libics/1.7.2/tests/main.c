#include <libics.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

static void check(int ok, const char *what) {
  if (!ok) {
    fprintf(stderr, "FAIL: %s\n", what);
    failures++;
  }
}

#ifdef _WIN32
#define SEP "\\"
#else
#define SEP "/"
#endif

static void test_path(char *out, size_t n, const char *name) {
  const char *dir = getenv("TMPDIR");
  if (dir == NULL || *dir == '\0') dir = getenv("TEMP");
  if (dir == NULL || *dir == '\0') dir = ".";
  snprintf(out, n, "%s" SEP "%s", dir, name);
}

/* Writes a 3x2 uint16 image and reads it back; version 1 puts the data in a
   separate .ids file, version 2 inside the .ics file. */
static void round_trip(const char *name, const char *wmode,
                       Ics_Compression compr, int expect_gzip) {
  static const unsigned short pixels[6] = {1, 2, 3, 4, 5, 6};
  const size_t dims[2] = {3, 2};
  char path[1024], file[1100], ids[1100];
  unsigned short out[6];
  size_t outdims[2] = {0, 0};
  Ics_DataType dt;
  int ndims = 0;
  double origin = 0, scale = 0;
  char units[ICS_STRLEN_OTHER + 1] = "";
  char key[ICS_STRLEN_TOKEN + 1] = "", value[ICS_LINE_LENGTH] = "";
  int nhist = -1;
  ICS *ics = NULL;
  FILE *f;
  long len;
  unsigned char *raw;
  size_t i, magic = 0;

  test_path(path, sizeof path, name);
  snprintf(file, sizeof file, "%s.ics", path);
  snprintf(ids, sizeof ids, "%s.ids", path);

  check(IcsOpen(&ics, file, wmode) == IcsErr_Ok, "open for writing");
  check(IcsSetLayout(ics, Ics_uint16, 2, dims) == IcsErr_Ok, "set layout");
  check(IcsSetData(ics, pixels, sizeof pixels) == IcsErr_Ok, "set data");
  check(IcsSetCompression(ics, compr, 6) == IcsErr_Ok, "set compression");
  check(IcsSetPosition(ics, 0, 1.5, 0.25, "um") == IcsErr_Ok, "set position");
  check(IcsAddHistoryString(ics, "note", "hello") == IcsErr_Ok, "add history");
  /* pixels must stay alive until IcsClose */
  check(IcsClose(ics) == IcsErr_Ok, "close after writing");

  check(IcsVersion(file, 1) == (wmode[1] == '2' ? 2 : 1), "file version");

  ics = NULL;
  check(IcsOpen(&ics, file, "r") == IcsErr_Ok, "open for reading");
  check(IcsGetLayout(ics, &dt, &ndims, outdims) == IcsErr_Ok, "get layout");
  check(dt == Ics_uint16, "data type");
  check(ndims == 2 && outdims[0] == 3 && outdims[1] == 2, "dimensions");
  check(IcsGetDataSize(ics) == sizeof pixels, "data size");
  memset(out, 0, sizeof out);
  check(IcsGetData(ics, out, sizeof out) == IcsErr_Ok, "get data");
  check(memcmp(out, pixels, sizeof pixels) == 0, "pixel values");
  check(IcsGetPosition(ics, 0, &origin, &scale, units) == IcsErr_Ok,
        "get position");
  check(origin == 1.5 && scale == 0.25 && strcmp(units, "um") == 0,
        "position values");
  check(IcsGetNumHistoryStrings(ics, &nhist) == IcsErr_Ok && nhist == 1,
        "history count");
  check(IcsGetHistoryKeyValue(ics, key, value, IcsWhich_First) == IcsErr_Ok &&
            strcmp(key, "note") == 0 && strcmp(value, "hello") == 0,
        "history entry");
  check(IcsClose(ics) == IcsErr_Ok, "close after reading");

  /* The gzip stream starts with 1f 8b somewhere in the written file. */
  f = fopen(wmode[1] == '2' ? file : ids, "rb");
  check(f != NULL, "open written data");
  if (f != NULL) {
    fseek(f, 0, SEEK_END);
    len = ftell(f);
    fseek(f, 0, SEEK_SET);
    raw = malloc((size_t)len);
    if (raw != NULL && fread(raw, 1, (size_t)len, f) == (size_t)len) {
      for (i = 0; i + 1 < (size_t)len; i++)
        if (raw[i] == 0x1f && raw[i + 1] == 0x8b) magic = 1;
    }
    check(magic == (size_t)expect_gzip, "gzip stream present only if asked");
    free(raw);
    fclose(f);
  }
  remove(file);
  remove(ids);
}

int main(void) {
  ICS *ics = NULL;

  check(strcmp(IcsGetLibVersion(), ICSLIB_VERSION) == 0, "library version");
  check(strcmp(ICSLIB_VERSION, "1.7.2") == 0, "header version");
  check(IcsGetErrorText(IcsErr_Ok) != NULL && *IcsGetErrorText(IcsErr_Ok),
        "error text");

  round_trip("cabin-libics-v1", "w1", IcsCompr_uncompressed, 0);
  round_trip("cabin-libics-v2", "w2", IcsCompr_uncompressed, 0);
  round_trip("cabin-libics-v2z", "w2", IcsCompr_gzip, 1);

  {
    char missing[1100];
    test_path(missing, sizeof missing, "cabin-libics-missing.ics");
    check(IcsOpen(&ics, missing, "r") == IcsErr_FOpenIcs,
          "missing file is rejected");
    check(IcsVersion(missing, 1) == 0, "missing file has no version");
  }

  if (failures != 0) return 1;
  puts("libics C OK");
  return 0;
}
