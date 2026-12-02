// The C++ consumer: cwalk.h from C++, with the path-segment iterator, the
// join of several paths, segment replacement and intersection.
#include <cwalk.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, int line) {
    if (!ok) {
        std::printf("FAILED line %d\n", line);
        ++failures;
    }
}

}  // namespace

#define CHECK(cond) check((cond), __LINE__)

int main() {
    char buf[64];
    cwk_path_set_style(CWK_STYLE_UNIX);

    std::vector<std::string> segments;
    cwk_segment seg;
    if (cwk_path_get_first_segment("/usr//local/./lib/../bin", &seg)) {
        do {
            segments.emplace_back(seg.begin, seg.size);
        } while (cwk_path_get_next_segment(&seg));
    }
    const std::vector<std::string> expected = {"usr", "local", ".", "lib", "..", "bin"};
    CHECK(segments == expected);

    cwk_path_get_first_segment("/usr/../x", &seg);
    CHECK(cwk_path_get_segment_type(&seg) == CWK_NORMAL);
    cwk_path_get_next_segment(&seg);
    CHECK(cwk_path_get_segment_type(&seg) == CWK_BACK);

    const char *paths[] = {"/a", "b/", "../c", nullptr};
    CHECK(cwk_path_join_multiple(paths, buf, sizeof buf) == 4);
    CHECK(std::strcmp(buf, "/a/c") == 0);

    // The segment is replaced in a copy; the path itself is untouched.
    const char *path = "/one/two/three";
    cwk_path_get_first_segment(path, &seg);
    cwk_path_get_next_segment(&seg);
    CHECK(cwk_path_change_segment(&seg, "2", buf, sizeof buf) == 12);
    CHECK(std::strcmp(buf, "/one/2/three") == 0);

    CHECK(cwk_path_get_intersection("/one/two/three", "/one/two/four") == 8);

    cwk_path_set_style(CWK_STYLE_WINDOWS);
    CHECK(cwk_path_get_relative("C:\\foo\\bar\\baz\\", "C:/foo/bar/file.txt", buf, sizeof buf) == 11);
    CHECK(std::strcmp(buf, "..\\file.txt") == 0);
    CHECK(cwk_path_is_separator("\\") && cwk_path_is_separator("/"));

    cwk_path_set_style(CWK_STYLE_UNIX);
    CHECK(!cwk_path_is_separator("\\"));

    if (failures == 0) std::puts("ok");
    return failures != 0;
}
