// The C consumer: cwalk's Unix and Windows path styles, with exact results
// and lengths, a truncating buffer, and the platform's default style.
#include <cwalk.h>

#include <stdio.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      printf("FAILED line %d: %s\n", __LINE__, #cond);                         \
      failures++;                                                              \
    }                                                                          \
  } while (0)

int main(void) {
  char buf[64];
  char small[8];
  const char *s;
  size_t len;

#ifdef _WIN32
  CHECK(cwk_path_get_style() == CWK_STYLE_WINDOWS);
#else
  CHECK(cwk_path_get_style() == CWK_STYLE_UNIX);
#endif

  cwk_path_set_style(CWK_STYLE_UNIX);
  CHECK(cwk_path_join("/usr/local", "bin", buf, sizeof buf) == 14);
  CHECK(strcmp(buf, "/usr/local/bin") == 0);

  CHECK(cwk_path_normalize("/var/log/../tmp/./x//", buf, sizeof buf) == 10);
  CHECK(strcmp(buf, "/var/tmp/x") == 0);
  CHECK(cwk_path_normalize("../a/../../b", buf, sizeof buf) == 7);
  CHECK(strcmp(buf, "../../b") == 0);
  CHECK(cwk_path_normalize("/../a", buf, sizeof buf) == 2);
  CHECK(strcmp(buf, "/a") == 0);

  CHECK(cwk_path_get_absolute("/home/u", "../v/f.txt", buf, sizeof buf) == 13);
  CHECK(strcmp(buf, "/home/v/f.txt") == 0);
  CHECK(cwk_path_get_relative("/a/b/c", "/a/d/e.txt", buf, sizeof buf) == 13);
  CHECK(strcmp(buf, "../../d/e.txt") == 0);
  CHECK(cwk_path_is_absolute("/a") && !cwk_path_is_relative("/a"));
  CHECK(cwk_path_is_relative("a/b") && !cwk_path_is_absolute("a/b"));

  cwk_path_get_basename("/dir/file.tar.gz", &s, &len);
  CHECK(len == 11 && strncmp(s, "file.tar.gz", len) == 0);
  CHECK(cwk_path_get_extension("/dir/file.tar.gz", &s, &len));
  CHECK(len == 3 && strncmp(s, ".gz", len) == 0);
  cwk_path_get_dirname("/one/two/three.txt", &len);
  CHECK(len == 9);
  CHECK(cwk_path_change_extension("/dir/file.txt", ".md", buf, sizeof buf) ==
        12);
  CHECK(strcmp(buf, "/dir/file.md") == 0);

  /* Too small a buffer: the full length is returned, the content truncated. */
  CHECK(cwk_path_join("/usr/local", "bin", small, sizeof small) == 14);
  CHECK(strcmp(small, "/usr/lo") == 0);

  cwk_path_set_style(CWK_STYLE_WINDOWS);
  cwk_path_get_root("C:\\test.txt", &len);
  CHECK(len == 3);
  cwk_path_get_root("\\\\server\\share\\test.txt", &len);
  CHECK(len == 15);
  CHECK(cwk_path_normalize("C:/this/is/../a/test", buf, sizeof buf) == 14);
  CHECK(strcmp(buf, "C:\\this\\a\\test") == 0);
  CHECK(cwk_path_get_style() == CWK_STYLE_WINDOWS);

  CHECK(cwk_path_guess_style("C:\\dir\\f") == CWK_STYLE_WINDOWS);
  CHECK(cwk_path_guess_style("/dir/f") == CWK_STYLE_UNIX);

  if (failures == 0)
    puts("ok");
  return failures != 0;
}
