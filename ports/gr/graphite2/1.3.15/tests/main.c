#include <graphite2/Font.h>
#include <graphite2/Segment.h>

#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                              \
  do {                                                           \
    if (!(cond)) {                                               \
      fprintf(stderr, "%s:%d: %s failed\n", __FILE__, __LINE__, \
              #cond);                                            \
      return 1;                                                  \
    }                                                            \
  } while (0)

static unsigned int requested[8];
static int requests;
static const void *seen_handle;

static const void *get_table(const void *handle, unsigned int name,
                             size_t *len) {
  seen_handle = handle;
  if (requests < 8) requested[requests] = name;
  requests++;
  *len = 0;
  return NULL;
}

int main(void) {
  int major = 0, minor = 0, bugfix = 0;
  char tag[5];
  const char *text = "h\xC3\xA9llo";
  const char *bad = "a\x80" "b";
  const void *error = text;
  int handle = 42;
  gr_face_ops ops;

  gr_engine_version(&major, &minor, &bugfix);
  CHECK(major == 1 && minor == 3 && bugfix == 15);
  CHECK(major == GR2_VERSION_MAJOR && minor == GR2_VERSION_MINOR &&
        bugfix == GR2_VERSION_BUGFIX);

  CHECK(gr_str_to_tag("Silf") == 0x53696C66u);
  CHECK(gr_str_to_tag("cmap") == 0x636D6170u);
  gr_tag_to_str(0x53696C66u, tag);
  CHECK(strcmp(tag, "Silf") == 0);

  /* "h\xC3\xA9llo" is "hello" with U+00E9 as two UTF-8 bytes. */
  CHECK(gr_count_unicode_characters(gr_utf8, text, text + 6, &error) == 5);
  CHECK(error == NULL);
  CHECK(gr_count_unicode_characters(gr_utf8, text, NULL, &error) == 5);
  CHECK(error == NULL);
  CHECK(gr_count_unicode_characters(gr_utf8, bad, bad + 3, &error) == 1);
  CHECK(error == bad + 1);

  /* A face without a Silf table does not load. */
  ops.size = sizeof ops;
  ops.get_table = get_table;
  ops.release_table = NULL;
  CHECK(gr_make_face_with_ops(&handle, &ops, gr_face_default) == NULL);
  CHECK(requests == 1);
  CHECK(requested[0] == 0x53696C66u);
  CHECK(seen_handle == &handle);

  CHECK(gr_make_file_face("no-such-file.ttf", gr_face_default) == NULL);

  puts("graphite2 C consumer: ok");
  return 0;
}
