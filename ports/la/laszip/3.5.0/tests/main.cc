#include <laszip/laszip_api.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) {                                                        \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                         \
    }                                                                     \
  } while (0)

static const double xyz[3][3] = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};

static void write_file(const char* path, int compress) {
  laszip_POINTER writer = 0;
  laszip_header_struct* header = 0;
  laszip_point_struct* point = 0;
  int i;

  CHECK(laszip_create(&writer) == 0);
  CHECK(laszip_get_header_pointer(writer, &header) == 0);
  header->version_major = 1;
  header->version_minor = 2;
  header->point_data_format = 1;
  header->point_data_record_length = 28;
  header->number_of_point_records = 3;
  header->number_of_points_by_return[0] = 3;
  header->x_scale_factor = header->y_scale_factor = header->z_scale_factor = 0.01;
  header->x_offset = header->y_offset = header->z_offset = 0;
  header->min_x = 1; header->max_x = 7;
  header->min_y = 2; header->max_y = 8;
  header->min_z = 3; header->max_z = 9;
  CHECK(laszip_open_writer(writer, path, compress) == 0);
  CHECK(laszip_get_point_pointer(writer, &point) == 0);
  for (i = 0; i < 3; ++i) {
    CHECK(laszip_set_coordinates(writer, xyz[i]) == 0);
    point->return_number = 1;
    point->number_of_returns = 1;
    CHECK(laszip_write_point(writer) == 0);
  }
  CHECK(laszip_close_writer(writer) == 0);
  CHECK(laszip_destroy(writer) == 0);
}

static void read_file(const char* path, int compressed) {
  laszip_POINTER reader = 0;
  laszip_header_struct* header = 0;
  laszip_point_struct* point = 0;
  laszip_BOOL is_compressed = -1;
  const int expected_x[3] = {100, 400, 700};
  int i;

  CHECK(laszip_create(&reader) == 0);
  CHECK(laszip_open_reader(reader, path, &is_compressed) == 0);
  CHECK(is_compressed == compressed);
  CHECK(laszip_get_header_pointer(reader, &header) == 0);
  CHECK(header->number_of_point_records == 3);
  CHECK(laszip_get_point_pointer(reader, &point) == 0);
  for (i = 0; i < 3; ++i) {
    double c[3];
    CHECK(laszip_read_point(reader) == 0);
    CHECK(laszip_get_coordinates(reader, c) == 0);
    CHECK(c[0] == xyz[i][0] && c[1] == xyz[i][1] && c[2] == xyz[i][2]);
    CHECK(point->X == expected_x[i]);
  }
  CHECK(laszip_read_point(reader) != 0);
  CHECK(laszip_close_reader(reader) == 0);
  CHECK(laszip_destroy(reader) == 0);
}

/* The working directory is read-only under `cabin run`; use the build directory. */
static void path_in(char* out, size_t n, const char* dir, const char* name) {
  snprintf(out, n, "%s/%s", dir, name);
}

int main(void) {
  const char* dir = getenv("CABIN_PROFILE_DIR");
  char laz[4096], las[4096], missing[4096];
  laszip_U8 major = 0, minor = 0;
  laszip_U16 revision = 0;
  laszip_U32 build = 0;
  laszip_POINTER reader = 0;
  laszip_BOOL is_compressed = 0;
  laszip_CHAR* error = 0;

  if (dir == 0 || strlen(dir) + 32 > sizeof laz) {
    fputs("CABIN_PROFILE_DIR is not usable\n", stderr);
    return 1;
  }
  path_in(laz, sizeof laz, dir, "laszip-test.laz");
  path_in(las, sizeof las, dir, "laszip-test.las");
  path_in(missing, sizeof missing, dir, "laszip-missing.laz");

  CHECK(laszip_get_version(&major, &minor, &revision, &build) == 0);
  CHECK(major == 3 && minor == 5 && revision == 0 && build == 251017);

  write_file(laz, 1);
  read_file(laz, 1);
  write_file(las, 0);
  read_file(las, 0);
  remove(laz);
  remove(las);

  CHECK(laszip_create(&reader) == 0);
  CHECK(laszip_open_reader(reader, missing, &is_compressed) != 0);
  CHECK(laszip_get_error(reader, &error) == 0);
  CHECK(error != 0 && strlen(error) > 0);
  CHECK(laszip_destroy(reader) == 0);

  if (failures) return 1;
  puts("ok");
  return 0;
}
