/* GLFW for Cabin: on Linux, generates what upstream's build does for the
 * Wayland backend: a header and the code of each protocol in deps/wayland. */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void fail(const char *message) {
    fprintf(stderr, "glfw: %s\n", message);
    exit(1);
}

static const char *need(const char *name) {
    const char *value = getenv(name);
    if (!value || !*value) fail(name);
    return value;
}

static void generate(const char *mode, const char *protocol, const char *suffix) {
    char command[512];
    snprintf(command, sizeof command,
             "wayland-scanner %s \"$CABIN_MANIFEST_DIR/deps/wayland/%s.xml\" "
             "\"$CABIN_OUT_DIR/%s-client-protocol%s.h\"",
             mode, protocol, protocol, suffix);
    if (system(command) != 0)
        fail("wayland-scanner failed; install it (Debian and Ubuntu: libwayland-bin)");
}

/* Whether the C library has memfd_create, asked as CMake's
 * check_function_exists asks: by linking a call of it. */
static int has_memfd_create(void) {
    char path[4096];
    FILE *file;
    snprintf(path, sizeof path, "%s/memfd.c", need("TMPDIR"));
    if (!(file = fopen(path, "w"))) fail("cannot write to TMPDIR");
    fputs("char memfd_create(void);\nint main(void) { return memfd_create(); }\n", file);
    if (fclose(file) != 0) fail("cannot write to TMPDIR");
    return system("\"$CABIN_CC\" -fno-builtin \"$TMPDIR/memfd.c\" -o \"$TMPDIR/memfd\" "
                  ">\"$TMPDIR/memfd.log\" 2>&1") == 0;
}

int main(void) {
    static const char *const protocols[] = {
        "fractional-scale-v1",
        "idle-inhibit-unstable-v1",
        "pointer-constraints-unstable-v1",
        "relative-pointer-unstable-v1",
        "viewporter",
        "wayland",
        "xdg-activation-v1",
        "xdg-decoration-unstable-v1",
        "xdg-shell",
    };
    size_t i;
    FILE *result;
    if (strcmp(need("CABIN_TARGET_OS"), "linux") != 0) return 0;
    for (i = 0; i < sizeof protocols / sizeof *protocols; i++) {
        generate("client-header", protocols[i], "");
        generate("private-code", protocols[i], "-code");
    }
    if (!(result = fopen(need("CABIN_RESULT_FILE"), "w"))) fail("cannot write the result");
    fprintf(result, "include-dir glfw3 %s\n", need("CABIN_OUT_DIR"));
    if (has_memfd_create()) fputs("define glfw3 HAVE_MEMFD_CREATE\n", result);
    fprintf(result, "rerun-if-changed %s/deps/wayland\n", need("CABIN_MANIFEST_DIR"));
    return fclose(result) != 0;
}
