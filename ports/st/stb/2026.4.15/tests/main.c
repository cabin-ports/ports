#define STB_SPRINTF_IMPLEMENTATION
#include <stb_sprintf.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>
#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#define STB_DS_IMPLEMENTATION
#include <stb_ds.h>
#include <stb_vorbis.c>
#undef CHECK

#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                              \
  do {                                                           \
    if (!(cond)) {                                               \
      fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                  \
    }                                                            \
  } while (0)

static unsigned char png[4096];
static int png_len;

static void sink(void *context, void *data, int size) {
  (void)context;
  if (png_len + size <= (int)sizeof png) memcpy(png + png_len, data, (size_t)size);
  png_len += size;
}

int main(void) {
  char buf[64];
  unsigned char pixels[4 * 3 * 3];
  unsigned char *back;
  int i, w, h, comp;
  int error = 0;
  struct entry { int key, value; } *map = NULL;
  int k = 42;

  hmput(map, k, 17);
  CHECK(hmget(map, k) == 17);
  hmfree(map);

  CHECK(stbsp_snprintf(buf, sizeof buf, "%d|%5.2f|%s|%x", 42, 3.14159, "ok", 255) == 14);
  CHECK(strcmp(buf, "42| 3.14|ok|ff") == 0);
  CHECK(stbsp_snprintf(buf, 4, "abcdefgh") == 8 && strcmp(buf, "abc") == 0);

  for (i = 0; i < (int)sizeof pixels; ++i) pixels[i] = (unsigned char)(i * 5 + 1);
  CHECK(stbi_write_png_to_func(sink, NULL, 4, 3, 3, pixels, 4 * 3) != 0);
  CHECK(png_len > 8 && png_len <= (int)sizeof png);
  CHECK(memcmp(png, "\x89PNG\r\n\x1a\n", 8) == 0);

  back = stbi_load_from_memory(png, png_len, &w, &h, &comp, 0);
  CHECK(back != NULL);
  CHECK(w == 4 && h == 3 && comp == 3);
  CHECK(memcmp(back, pixels, sizeof pixels) == 0);
  stbi_image_free(back);

  CHECK(stb_vorbis_open_memory(png, png_len, &error, NULL) == NULL);
  CHECK(error == VORBIS_missing_capture_pattern);

  png[1] = 'X';
  CHECK(stbi_load_from_memory(png, png_len, &w, &h, &comp, 0) == NULL);
  return 0;
}
