#include <graphite2/Font.h>
#include <graphite2/Segment.h>

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <vector>

#define CHECK(cond)                                                   \
  do {                                                                \
    if (!(cond)) {                                                    \
      std::fprintf(stderr, "%s:%d: %s failed\n", __FILE__, __LINE__, \
                   #cond);                                            \
      return 1;                                                       \
    }                                                                 \
  } while (0)

namespace {

std::vector<unsigned int> requested;
const void *seen_handle = NULL;

const void *get_table(const void *handle, unsigned int name, size_t *len) {
  seen_handle = handle;
  requested.push_back(name);
  *len = 0;
  return NULL;
}

}  // namespace

int main() {
  int major = 0, minor = 0, bugfix = 0;
  gr_engine_version(&major, &minor, &bugfix);
  CHECK(major == 1 && minor == 3 && bugfix == 15);
  CHECK(major == GR2_VERSION_MAJOR && minor == GR2_VERSION_MINOR &&
        bugfix == GR2_VERSION_BUGFIX);

  CHECK(gr_str_to_tag("Silf") == 0x53696C66u);
  CHECK(gr_str_to_tag("cmap") == 0x636D6170u);
  char tag[5];
  gr_tag_to_str(0x636D6170u, tag);
  CHECK(std::strcmp(tag, "cmap") == 0);

  // "h\xC3\xA9llo" is "hello" with U+00E9 as two UTF-8 bytes.
  const char text[] = "h\xC3\xA9llo";
  const void *error = text;
  CHECK(gr_count_unicode_characters(gr_utf8, text, text + 6, &error) == 5);
  CHECK(error == NULL);
  const char bad[] = "a\x80" "b";
  CHECK(gr_count_unicode_characters(gr_utf8, bad, bad + 3, &error) == 1);
  CHECK(error == bad + 1);

  // A face without a Silf table does not load.
  int handle = 42;
  const gr_face_ops ops = {sizeof(gr_face_ops), get_table, NULL};
  CHECK(gr_make_face_with_ops(&handle, &ops, gr_face_default) == NULL);
  CHECK(requested.size() == 1);
  CHECK(requested[0] == 0x53696C66u);
  CHECK(seen_handle == &handle);

  CHECK(gr_make_file_face("no-such-file.ttf", gr_face_default) == NULL);

  std::puts("graphite2 C++ consumer: ok");
  return 0;
}
