#include <libtcod.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond)                                                \
  do {                                                             \
    if (!(cond)) {                                                 \
      fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                  \
    }                                                              \
  } while (0)

/* A 4x1 RGBA PNG written for this test: two 2x1 tiles, (10,20,30,255)
   (40,50,60,255) and (200,100,50,255) (1,2,3,128). */
static const unsigned char tiles_png[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48,
    0x44, 0x52, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00,
    0x00, 0xf9, 0x3c, 0x0f, 0xcd, 0x00, 0x00, 0x00, 0x19, 0x49, 0x44, 0x41, 0x54, 0x78,
    0xda, 0x63, 0xe0, 0x12, 0x91, 0xfb, 0xaf, 0x61, 0x64, 0xf3, 0xff, 0x44, 0x8a, 0xd1,
    0x7f, 0x46, 0x26, 0xe6, 0x06, 0x00, 0x2f, 0x7c, 0x05, 0xb4, 0x32, 0x4d, 0x04, 0x6e,
    0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
};

static int same_rgba(TCOD_ColorRGBA c, int r, int g, int b, int a) {
  return c.r == r && c.g == g && c.b == b && c.a == a;
}

static void test_map(void) {
  /* A 5x5 open map with one wall at (3,2). */
  TCOD_Map* map = TCOD_map_new(5, 5);
  TCOD_map_clear(map, true, true);
  TCOD_map_set_properties(map, 3, 2, false, false);

  CHECK(TCOD_map_compute_fov(map, 2, 2, 0, true, FOV_SYMMETRIC_SHADOWCAST) == TCOD_E_OK);
  CHECK(TCOD_map_is_in_fov(map, 2, 2));
  CHECK(TCOD_map_is_in_fov(map, 3, 2)); /* the lit wall */
  CHECK(!TCOD_map_is_in_fov(map, 4, 2)); /* in its shadow */
  CHECK(TCOD_map_is_in_fov(map, 4, 1));
  CHECK(TCOD_map_is_in_fov(map, 4, 3));
  CHECK(TCOD_map_is_in_fov(map, 0, 2));
  CHECK(TCOD_map_compute_fov(map, 2, 2, 0, false, FOV_SYMMETRIC_SHADOWCAST) == TCOD_E_OK);
  CHECK(!TCOD_map_is_in_fov(map, 3, 2));

  TCOD_path_t path = TCOD_path_new_using_map(map, 1.41f);
  CHECK(TCOD_path_compute(path, 0, 0, 4, 0));
  CHECK(TCOD_path_size(path) == 4);
  for (int i = 0; i < 4; ++i) {
    int x = -1;
    int y = -1;
    TCOD_path_get(path, i, &x, &y);
    CHECK(x == i + 1 && y == 0);
  }
  TCOD_path_delete(path);

  TCOD_Dijkstra* dijkstra = TCOD_dijkstra_new(map, 1.41f);
  TCOD_dijkstra_compute(dijkstra, 2, 2);
  CHECK(fabsf(TCOD_dijkstra_get_distance(dijkstra, 0, 2) - 2.0f) < 1e-4f);
  CHECK(fabsf(TCOD_dijkstra_get_distance(dijkstra, 4, 2) - 2.82f) < 1e-4f); /* around the wall */
  TCOD_dijkstra_delete(dijkstra);
  TCOD_map_delete(map);
}

static void test_printing(void) {
  /* UTF-8 decoding and word wrap, through utf8proc. */
  TCOD_Console* console = TCOD_console_new(5, 3);
  TCOD_PrintParamsRGB params = {0};
  params.width = 3;
  CHECK(TCOD_printf_rgb(console, params, "%s", "h\xC3\xA9 ab") == 2);
  CHECK(console->tiles[0].ch == 'h');
  CHECK(console->tiles[1].ch == 0xE9);
  CHECK(console->tiles[5].ch == 'a');
  CHECK(console->tiles[6].ch == 'b');
  CHECK(TCOD_printf_rgb(console, params, "%s", "\xC3") < 0); /* truncated sequence */
  TCOD_console_delete(console);
}

static void test_rexpaint(void) {
  /* A zlib-compressed REXPaint round trip. */
  TCOD_Console* console = TCOD_console_new(20, 20);
  for (int i = 0; i < 20 * 20; ++i) {
    console->tiles[i].ch = '#';
    console->tiles[i].fg = (TCOD_ColorRGBA){1, 2, 3, 255};
    console->tiles[i].bg = (TCOD_ColorRGBA){4, 5, 6, 255};
  }
  console->tiles[21].ch = '@';
  const TCOD_Console* consoles[1] = {console};
  int bound = TCOD_save_xp_to_memory(1, consoles, 0, NULL, 9);
  CHECK(bound > 0);
  unsigned char* buffer = malloc((size_t)bound);
  int written = TCOD_save_xp_to_memory(1, consoles, bound, buffer, 9);
  /* 400 tiles of 10 bytes each compress to far less. */
  CHECK(written > 0 && written < 400);
  TCOD_Console* loaded = NULL;
  CHECK(TCOD_load_xp_from_memory(written, buffer, 1, &loaded) == 1);
  if (loaded) {
    CHECK(loaded->w == 20 && loaded->h == 20);
    CHECK(loaded->tiles[0].ch == '#');
    CHECK(loaded->tiles[21].ch == '@');
    CHECK(same_rgba(loaded->tiles[399].fg, 1, 2, 3, 255));
    CHECK(same_rgba(loaded->tiles[399].bg, 4, 5, 6, 255));
    TCOD_console_delete(loaded);
  }
  free(buffer);
  TCOD_console_delete(console);
}

static void test_tileset(void) {
  /* A tileset decoded from PNG data by lodepng. */
  TCOD_Tileset* tileset = TCOD_tileset_load_mem(sizeof(tiles_png), tiles_png, 2, 1, 0, NULL);
  CHECK(tileset != NULL);
  if (!tileset) return;
  CHECK(TCOD_tileset_get_tile_width_(tileset) == 2);
  CHECK(TCOD_tileset_get_tile_height_(tileset) == 1);
  TCOD_ColorRGBA pixels[2];
  memset(pixels, 0, sizeof(pixels));
  CHECK(TCOD_tileset_get_tile_(tileset, 0, pixels) == TCOD_E_OK);
  CHECK(same_rgba(pixels[0], 10, 20, 30, 255));
  CHECK(same_rgba(pixels[1], 40, 50, 60, 255));
  CHECK(TCOD_tileset_get_tile_(tileset, 1, pixels) == TCOD_E_OK);
  CHECK(same_rgba(pixels[0], 200, 100, 50, 255));
  CHECK(same_rgba(pixels[1], 1, 2, 3, 128));
  TCOD_tileset_delete(tileset);
}

int main(void) {
  test_map();
  test_printing();
  test_rexpaint();
  test_tileset();
  if (failures) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  printf("libtcod %s: ok\n", TCOD_STRVERSION);
  return 0;
}
