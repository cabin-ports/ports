#include <stdio.h>
#include <string.h>

#include "flatcc/reflection/reflection_builder.h"
#include "flatcc/reflection/reflection_reader.h"
#include "flatcc/reflection/reflection_verifier.h"

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                              \
    }                                                                        \
  } while (0)

int main(void) {
  flatcc_builder_t B;
  size_t size = 0;
  void *buf;
  reflection_Schema_table_t schema;

  CHECK(flatcc_builder_init(&B) == 0);
  CHECK(reflection_Schema_start_as_root(&B) == 0);
  CHECK(reflection_Schema_objects_start(&B) == 0);
  CHECK(reflection_Schema_objects_end(&B) == 0);
  CHECK(reflection_Schema_enums_start(&B) == 0);
  CHECK(reflection_Schema_enums_end(&B) == 0);
  CHECK(reflection_Schema_file_ident_create_str(&B, "MONS") == 0);
  CHECK(reflection_Schema_file_ext_create_str(&B, "mon") == 0);
  CHECK(reflection_Schema_end_as_root(&B) != 0);

  buf = flatcc_builder_finalize_aligned_buffer(&B, &size);
  CHECK(buf != NULL);
  CHECK(size > 8);
  CHECK(memcmp((const char *)buf + 4, "BFBS", 4) == 0);
  CHECK(flatbuffers_has_identifier(buf, "BFBS"));
  CHECK(reflection_Schema_verify_as_root(buf, size) == flatcc_verify_ok);

  schema = reflection_Schema_as_root(buf);
  CHECK(schema != NULL);
  CHECK(flatbuffers_string_len(reflection_Schema_file_ident(schema)) == 4);
  CHECK(strcmp(reflection_Schema_file_ident(schema), "MONS") == 0);
  CHECK(flatbuffers_string_len(reflection_Schema_file_ext(schema)) == 3);
  CHECK(strcmp(reflection_Schema_file_ext(schema), "mon") == 0);

  CHECK(reflection_Schema_verify_as_root(buf, size / 2) != flatcc_verify_ok);
  CHECK(reflection_Schema_verify_as_root(buf, 4) != flatcc_verify_ok);

  flatcc_builder_aligned_free(buf);
  flatcc_builder_clear(&B);
  return 0;
}
