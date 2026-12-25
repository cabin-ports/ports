/* SDL for Cabin: on Linux, writes the SDL_build_config.h that upstream's
 * CMakeLists.txt and cmake/sdlchecks.cmake would: with the backends whose
 * development files this machine has, and the names of the libraries they
 * load.  It also generates the code of the Wayland protocols. */
#define _POSIX_C_SOURCE 200809L
#define _CRT_SECURE_NO_WARNINGS
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define popen _popen
#define pclose _pclose
#endif

#define COUNT(array) (sizeof(array) / sizeof *(array))

static FILE *config;

static void fail(const char *format, ...) {
    va_list args;
    va_start(args, format);
    fputs("sdl3: ", stderr);
    vfprintf(stderr, format, args);
    fputc('\n', stderr);
    va_end(args);
    exit(1);
}

static const char *need(const char *name) {
    const char *value = getenv(name);
    if (!value || !*value) fail("%s is not set", name);
    return value;
}

/* Whether a shell command succeeds. */
static int run(const char *format, ...) {
    char command[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(command, sizeof command, format, args);
    va_end(args);
    return system(command) == 0;
}

/* The first line a shell command prints. */
static void capture(char *line, size_t size, const char *format, ...) {
    char command[1024];
    FILE *output;
    va_list args;
    va_start(args, format);
    vsnprintf(command, sizeof command, format, args);
    va_end(args);
    if (!(output = popen(command, "r"))) fail("cannot run a shell");
    if (!fgets(line, (int)size, output)) *line = '\0';
    line[strcspn(line, "\n")] = '\0';
    pclose(output);
}

static FILE *create(const char *name) {
    char path[4096];
    FILE *file;
    snprintf(path, sizeof path, "%s/%s", need("CABIN_OUT_DIR"), name);
    if (!(file = fopen(path, "w"))) fail("cannot write %s", path);
    return file;
}

static void define(const char *name) {
    if (name) fprintf(config, "#define %s 1\n", name);
}

/* Whether a program that starts with `declarations` and returns `value`
 * compiles and links. */
static int compiles(const char *declarations, const char *value) {
    char path[4096];
    FILE *file;
    snprintf(path, sizeof path, "%s/probe.c", need("TMPDIR"));
    if (!(file = fopen(path, "w"))) fail("cannot write %s", path);
    fprintf(file, "#define _GNU_SOURCE 1\n%s\nint main(void) { return %s; }\n", declarations, value);
    if (fclose(file) != 0) fail("cannot write %s", path);
    return run("\"$CABIN_CC\" -pthread -I\"$CABIN_OUT_DIR/include\" \"$TMPDIR/probe.c\" -o \"$TMPDIR/probe\" "
               ">\"$TMPDIR/probe.log\" 2>&1");
}

static int has_header(const char *header) {
    char include[256];
    snprintf(include, sizeof include, "#include <%s>", header);
    return compiles(include, "0");
}

/* Defines HAVE_<NAME> where `header` declares the function and the C library has it. */
static int function(const char *header, const char *name) {
    char include[256], value[256], macro[256];
    size_t i, length;
    snprintf(include, sizeof include, "#include <%s>", header);
    snprintf(value, sizeof value, "&%s == 0", name);
    if (!compiles(include, value)) return 0;
    length = (size_t)snprintf(macro, sizeof macro, "HAVE_%s", name);
    for (i = 0; i < length; i++) macro[i] = (char)toupper((unsigned char)macro[i]);
    define(macro);
    return 1;
}

/* Whether pkg-config has the modules.  Copies their headers from where the
 * compiler does not look by itself: a script can name an include directory
 * only under CABIN_OUT_DIR. */
static int module(const char *modules) {
    if (!run("pkg-config --exists '%s' >\"$TMPDIR/pkg-config.log\" 2>&1", modules)) return 0;
    if (!run("for flag in $(pkg-config --cflags-only-I '%s'); do "
             "cp -RL \"${flag#-I}/.\" \"$CABIN_OUT_DIR/include\" || exit 1; done", modules))
        fail("cannot copy the headers of %s", modules);
    return 1;
}

/* Defines `macro` as the name a program loads the shared library by, such
 * as libX11.so.6, as upstream derives it: from the file lib<name>.so leads
 * to.  That file is in a directory pkg-config names for the module, or where
 * the compiler looks by itself; otherwise the compiler answers the bare
 * name. */
static int library(const char *macro, const char *name, const char *module) {
    char file[256];
    capture(file, sizeof file,
            "file=$(\"$CABIN_CC\" -print-file-name=lib%s.so); "
            "for flag in $(pkg-config --libs-only-L '%s' 2>\"$TMPDIR/pkg-config.log\"); do "
            "[ -e \"${flag#-L}/lib%s.so\" ] && file=${flag#-L}/lib%s.so; done; "
            "basename \"$(readlink -f \"$file\")\" | sed -E 's/(\\.[0-9]+)\\.[0-9.]*$/\\1/'",
            name, module, name, name);
    if (!strstr(file, ".so.")) return 0;
    fprintf(config, "#define %s \"%s\"\n", macro, file);
    return 1;
}

/* Defines <prefix>_MAJOR, _MINOR, and _PATCH from a module's version. */
static void version(const char *prefix, const char *name) {
    char line[256];
    int major, minor, patch;
    capture(line, sizeof line, "pkg-config --modversion '%s'", name);
    if (sscanf(line, "%d.%d.%d", &major, &minor, &patch) != 3) fail("unknown version of %s: %s", name, line);
    fprintf(config, "#define %s_MAJOR %d\n#define %s_MINOR %d\n#define %s_PATCH %d\n", prefix, major, prefix,
            minor, prefix, patch);
}

/* What upstream's checks find on every Linux, or select by default. */
static const char *const always[] = {
    "HAVE_GCC_ATOMICS", "HAVE_LIBC",
    /* Headers */
    "HAVE_ALLOCA_H", "HAVE_FLOAT_H", "HAVE_ICONV_H", "HAVE_INTTYPES_H", "HAVE_LIMITS_H", "HAVE_MALLOC_H",
    "HAVE_MATH_H", "HAVE_MEMORY_H", "HAVE_SIGNAL_H", "HAVE_STDARG_H", "HAVE_STDDEF_H",
    "HAVE_STDINT_H", "HAVE_STDIO_H", "HAVE_STDLIB_H", "HAVE_STRINGS_H", "HAVE_STRING_H", "HAVE_SYS_TYPES_H",
    "HAVE_WCHAR_H",
    /* The C library */
    "HAVE_ABS", "HAVE_ATOF", "HAVE_ATOI", "HAVE_BCOPY", "HAVE_CLOCK_GETTIME", "HAVE_DLOPEN", "HAVE_FDATASYNC",
    "HAVE_FSEEKO", "HAVE_GETAUXVAL", "HAVE_GETENV", "HAVE_GETHOSTNAME", "HAVE_GETPAGESIZE", "HAVE_GETRESGID",
    "HAVE_GETRESUID", "HAVE_GMTIME_R", "HAVE_ICONV", "HAVE_INDEX", "HAVE_INOTIFY", "HAVE_INOTIFY_INIT1",
    "HAVE_LOCALTIME_R", "HAVE_MALLOC", "HAVE_MEMCMP", "HAVE_MEMCPY", "HAVE_MEMMOVE", "HAVE_MEMSET",
    "HAVE_NANOSLEEP", "HAVE_NL_LANGINFO", "HAVE_O_CLOEXEC", "HAVE_POSIX_FALLOCATE", "HAVE_PPOLL",
    "HAVE_PTHREAD_CONDATTR_SETCLOCK", "HAVE_PTHREAD_SETNAME_NP", "HAVE_PUTENV", "HAVE_RINDEX",
    "HAVE_SA_SIGACTION", "HAVE_SETENV", "HAVE_SETJMP", "HAVE_SIGACTION", "HAVE_SIGTIMEDWAIT", "HAVE_ST_MTIM",
    "HAVE_STRCHR", "HAVE_STRCMP", "HAVE_STRLEN", "HAVE_STRNCMP", "HAVE_STRNLEN", "HAVE_STRPBRK",
    "HAVE_STRRCHR", "HAVE_STRSTR", "HAVE_STRTOD", "HAVE_STRTOK_R", "HAVE_STRTOL", "HAVE_STRTOLL",
    "HAVE_STRTOUL", "HAVE_STRTOULL", "HAVE_SYSCONF", "HAVE_UNSETENV", "HAVE_VSNPRINTF", "HAVE_VSSCANF",
    "HAVE_WCSCMP", "HAVE_WCSLEN", "HAVE_WCSNCMP", "HAVE_WCSNLEN", "HAVE_WCSSTR", "HAVE_WCSTOL", "HAVE__EXIT",
    /* The C library's mathematics */
    "HAVE_ACOS", "HAVE_ACOSF", "HAVE_ASIN", "HAVE_ASINF", "HAVE_ATAN", "HAVE_ATAN2", "HAVE_ATAN2F",
    "HAVE_ATANF", "HAVE_CEIL", "HAVE_CEILF", "HAVE_COPYSIGN", "HAVE_COPYSIGNF", "HAVE_COS", "HAVE_COSF",
    "HAVE_EXP", "HAVE_EXPF", "HAVE_FABS", "HAVE_FABSF", "HAVE_FLOOR", "HAVE_FLOORF", "HAVE_FMOD",
    "HAVE_FMODF", "HAVE_ISINF", "HAVE_ISINF_FLOAT_MACRO", "HAVE_ISNAN", "HAVE_ISNAN_FLOAT_MACRO", "HAVE_LOG",
    "HAVE_LOG10", "HAVE_LOG10F", "HAVE_LOGF", "HAVE_LROUND", "HAVE_LROUNDF", "HAVE_MODF", "HAVE_MODFF",
    "HAVE_POW", "HAVE_POWF", "HAVE_ROUND", "HAVE_ROUNDF", "HAVE_SCALBN", "HAVE_SCALBNF", "HAVE_SIN",
    "HAVE_SINF", "HAVE_SQRT", "HAVE_SQRTF", "HAVE_TAN", "HAVE_TANF", "HAVE_TRUNC", "HAVE_TRUNCF",
    /* SDL's own parts */
    "DYNAPI_NEEDS_DLOPEN", "SDL_AUDIO_DRIVER_DISK", "SDL_AUDIO_DRIVER_DUMMY", "SDL_CAMERA_DRIVER_DUMMY",
    "SDL_FILESYSTEM_UNIX", "SDL_FSOPS_POSIX", "SDL_GPU_VULKAN", "SDL_JOYSTICK_HIDAPI", "SDL_JOYSTICK_VIRTUAL",
    "SDL_LOADSO_DLOPEN", "SDL_POWER_LINUX", "SDL_PROCESS_POSIX", "SDL_SENSOR_DUMMY",
    "SDL_STORAGE_STEAM", "SDL_THREAD_PTHREAD", "SDL_THREAD_PTHREAD_RECURSIVE_MUTEX", "SDL_TIMER_UNIX",
    "SDL_TIME_UNIX", "SDL_VIDEO_DRIVER_DUMMY", "SDL_VIDEO_DRIVER_OFFSCREEN", "SDL_VIDEO_OPENGL_EGL",
    "SDL_VIDEO_OPENGL_ES2", "SDL_VIDEO_RENDER_GPU", "SDL_VIDEO_RENDER_OGL_ES2", "SDL_VIDEO_RENDER_VULKAN",
    "SDL_VIDEO_VULKAN",
};

/* Backends that need one library.  A module's headers are copied, unless a
 * header is given: that one the compiler finds by itself. */
static const struct {
    const char *module, *header, *library, *dynamic, *enable;
} backends[] = {
    {"alsa", "alsa/asoundlib.h", "asound", "SDL_AUDIO_DRIVER_ALSA_DYNAMIC", "SDL_AUDIO_DRIVER_ALSA"},
    {"jack", NULL, "jack", "SDL_AUDIO_DRIVER_JACK_DYNAMIC", "SDL_AUDIO_DRIVER_JACK"},
    {"libpulse >= 0.9.15", NULL, "pulse", "SDL_AUDIO_DRIVER_PULSEAUDIO_DYNAMIC",
     "SDL_AUDIO_DRIVER_PULSEAUDIO"},
    {"libpipewire-0.3 >= 0.3.44", NULL, "pipewire-0.3", "SDL_AUDIO_DRIVER_PIPEWIRE_DYNAMIC",
     "SDL_AUDIO_DRIVER_PIPEWIRE"},
    {"libpipewire-0.3 >= 0.3.44", NULL, "pipewire-0.3", "SDL_CAMERA_DRIVER_PIPEWIRE_DYNAMIC",
     "SDL_CAMERA_DRIVER_PIPEWIRE"},
    {"sndio", NULL, "sndio", "SDL_AUDIO_DRIVER_SNDIO_DYNAMIC", "SDL_AUDIO_DRIVER_SNDIO"},
    {"fribidi", NULL, "fribidi", "SDL_FRIBIDI_DYNAMIC", "HAVE_FRIBIDI_H"},
    {"libthai", NULL, "thai", "SDL_LIBTHAI_DYNAMIC", "HAVE_LIBTHAI_H"},
    {"libusb-1.0", NULL, "usb-1.0", "SDL_LIBUSB_DYNAMIC", "HAVE_LIBUSB"},
    {"libudev", "libudev.h", "udev", "SDL_UDEV_DYNAMIC", "HAVE_LIBUDEV_H"},
};

/* Upstream stops where X11 is there and one of these is not. */
static const struct {
    const char *header, *library, *module, *dynamic, *enable;
} x11_extensions[] = {
    {"X11/Xcursor/Xcursor.h", "Xcursor", "xcursor", "SDL_VIDEO_DRIVER_X11_DYNAMIC_XCURSOR", "SDL_VIDEO_DRIVER_X11_XCURSOR"},
    {"X11/extensions/Xfixes.h", "Xfixes", "xfixes", "SDL_VIDEO_DRIVER_X11_DYNAMIC_XFIXES", "SDL_VIDEO_DRIVER_X11_XFIXES"},
    {"X11/extensions/XInput2.h", "Xi", "xi", "SDL_VIDEO_DRIVER_X11_DYNAMIC_XINPUT2", "SDL_VIDEO_DRIVER_X11_XINPUT2"},
    {"X11/extensions/Xrandr.h", "Xrandr", "xrandr", "SDL_VIDEO_DRIVER_X11_DYNAMIC_XRANDR", "SDL_VIDEO_DRIVER_X11_XRANDR"},
    {"X11/extensions/scrnsaver.h", "Xss", "xscrnsaver", "SDL_VIDEO_DRIVER_X11_DYNAMIC_XSS", "SDL_VIDEO_DRIVER_X11_XSCRNSAVER"},
    {"X11/extensions/XTest.h", "Xtst", "xtst", "SDL_VIDEO_DRIVER_X11_DYNAMIC_XTEST", "SDL_VIDEO_DRIVER_X11_XTEST"},
};

static int x11(void) {
    char include[256];
    size_t i;
    if (!compiles("#include <X11/Xlib.h>\n#include <X11/extensions/Xext.h>", "0") ||
        !library("SDL_VIDEO_DRIVER_X11_DYNAMIC", "X11", "x11") ||
        !library("SDL_VIDEO_DRIVER_X11_DYNAMIC_XEXT", "Xext", "xext"))
        return 0;
    for (i = 0; i < COUNT(x11_extensions); i++) {
        snprintf(include, sizeof include, "#include <X11/Xlib.h>\n#include <%s>", x11_extensions[i].header);
        if (!compiles(include, "0") || !library(x11_extensions[i].dynamic, x11_extensions[i].library, x11_extensions[i].module))
            fail("X11 needs the development files of lib%s", x11_extensions[i].library);
        define(x11_extensions[i].enable);
    }
    define("SDL_VIDEO_DRIVER_X11");
    define("SDL_VIDEO_DRIVER_X11_HAS_XKBLIB");
    define("SDL_VIDEO_DRIVER_X11_SUPPORTS_GENERIC_EVENTS");
    define("SDL_VIDEO_DRIVER_X11_XDBE");
    define("SDL_VIDEO_DRIVER_X11_XINPUT2_SUPPORTS_MULTITOUCH");
    define("SDL_VIDEO_DRIVER_X11_XINPUT2_SUPPORTS_SCROLLINFO");
    define("SDL_VIDEO_DRIVER_X11_XSHAPE");
    define("SDL_VIDEO_DRIVER_X11_XSYNC");
    if (compiles("#include <X11/Xlib.h>\n#include <X11/extensions/XInput2.h>\nXIGesturePinchEvent *event;",
                 "XI_GesturePinchBegin"))
        define("SDL_VIDEO_DRIVER_X11_XINPUT2_SUPPORTS_GESTURE");
    return 1;
}

static int wayland(void) {
    if (!module("wayland-client >= 1.18 wayland-egl wayland-cursor egl xkbcommon >= 0.5.0") ||
        !library("SDL_VIDEO_DRIVER_WAYLAND_DYNAMIC", "wayland-client", "wayland-client") ||
        !library("SDL_VIDEO_DRIVER_WAYLAND_DYNAMIC_CURSOR", "wayland-cursor", "wayland-cursor") ||
        !library("SDL_VIDEO_DRIVER_WAYLAND_DYNAMIC_EGL", "wayland-egl", "wayland-egl") ||
        !library("SDL_VIDEO_DRIVER_WAYLAND_DYNAMIC_XKBCOMMON", "xkbcommon", "xkbcommon"))
        return 0;
    if (!run("for xml in \"$CABIN_MANIFEST_DIR\"/wayland-protocols/*.xml; do "
             "file=\"$CABIN_OUT_DIR/wayland/$(basename \"$xml\" .xml)\"; "
             "wayland-scanner client-header \"$xml\" \"$file-client-protocol.h\" && "
             "wayland-scanner private-code \"$xml\" \"$file-protocol.c\" && "
             "echo \"source SDL3 $file-protocol.c\" >>\"$CABIN_RESULT_FILE\" || exit 1; done"))
        fail("wayland-scanner failed; install it (Debian and Ubuntu: libwayland-bin)");
    define("SDL_VIDEO_DRIVER_WAYLAND");
    version("SDL_XKBCOMMON_VERSION", "xkbcommon");
    if (module("libdecor-0") && library("SDL_VIDEO_DRIVER_WAYLAND_DYNAMIC_LIBDECOR", "decor-0", "libdecor-0")) {
        define("HAVE_LIBDECOR_H");
        version("SDL_LIBDECOR_VERSION", "libdecor-0");
    }
    return 1;
}

/* Adds a source of a backend.  The manifest lists the others, which compile
 * without their backend's headers too. */
static void add_source(const char *directory, const char *name) {
    char source[64];
    FILE *file;
    snprintf(source, sizeof source, "%s.c", name);
    file = create(source);
    fprintf(file, "#include \"%s/%s.c\"\n", directory, name);
    if (fclose(file) != 0 || !run("echo \"source SDL3 $CABIN_OUT_DIR/%s.c\" >>\"$CABIN_RESULT_FILE\"", name))
        fail("cannot write %s", source);
}

int main(void) {
    size_t i;
    int with_x11, dbus, ibus;
    if (strcmp(need("CABIN_TARGET_OS"), "linux") != 0) return 0;
    if (!run("pkg-config --version >\"$TMPDIR/pkg-config.log\"")) fail("a Linux build needs pkg-config");
    if (!run("cd \"$CABIN_OUT_DIR\" && mkdir -p build_config include wayland")) fail("cannot write CABIN_OUT_DIR");
    config = create("build_config/SDL_build_config.h");
    fputs("#ifndef SDL_build_config_h_\n#define SDL_build_config_h_\n#include <SDL3/SDL_platform_defines.h>\n", config);
    fputs("#if __SIZEOF_POINTER__ == 4\n#define _FILE_OFFSET_BITS 64\n#define _TIME_BITS 64\n#endif\n", config);

    for (i = 0; i < COUNT(always); i++) define(always[i]);
    function("math.h", "isinff");
    function("math.h", "isnanf");
    function("spawn.h", "posix_spawn_file_actions_addchdir");
    function("spawn.h", "posix_spawn_file_actions_addchdir_np");
    function("stdio.h", "fopen64");
    function("stdio.h", "fseeko64");
    function("string.h", "strlcat");
    function("string.h", "strlcpy");
    function("sys/mman.h", "memfd_create");
    function("wchar.h", "wcslcat");
    function("wchar.h", "wcslcpy");
    if (!function("semaphore.h", "sem_clockwait")) define("HAVE_SEM_TIMEDWAIT");

    /* The kernel's headers are a package of their own on some systems. */
    if (compiles("#include <linux/input.h>", "EVIOCGNAME(1) == 0")) {
        define("HAVE_LINUX_INPUT_H");
        define("SDL_HAPTIC_LINUX");
        define("SDL_INPUT_LINUXEV");
        define("SDL_JOYSTICK_LINUX");
    } else {
        define("SDL_HAPTIC_DUMMY");
        add_source("haptic/dummy", "SDL_syshaptic");
    }
    if (compiles("#include <linux/kd.h>\n#include <linux/keyboard.h>\nstruct kbentry entry;", "KDGKBENT == KG_CTRL"))
        define("SDL_INPUT_LINUXKD");
    if (has_header("linux/videodev2.h")) define("SDL_CAMERA_DRIVER_V4L2");

    with_x11 = x11();
    if (with_x11) {
        add_source("video/x11", "SDL_x11pen");
    } else {
        define("EGL_NO_X11");
        define("MESA_EGL_NO_X11_HEADERS");
    }
    if (!wayland() && !with_x11)
        fail("a Linux build needs the development files of X11 or Wayland; upstream's docs/README-linux.md lists the "
             "packages");
    if (compiles("#include <GL/gl.h>\n#include <GL/glext.h>", "0")) {
        define("SDL_VIDEO_OPENGL");
        define("SDL_VIDEO_RENDER_OGL");
    }
    if (has_header("GL/glx.h")) define("SDL_VIDEO_OPENGL_GLX");
    if (compiles("#include <GLES/gl.h>\n#include <GLES/glext.h>", "0")) define("SDL_VIDEO_OPENGL_ES");
    if (module("libdrm gbm") && library("SDL_VIDEO_DRIVER_KMSDRM_DYNAMIC", "drm", "libdrm") &&
        library("SDL_VIDEO_DRIVER_KMSDRM_DYNAMIC_GBM", "gbm", "gbm"))
        define("SDL_VIDEO_DRIVER_KMSDRM");

    for (i = 0; i < COUNT(backends); i++) {
        if ((backends[i].header ? has_header(backends[i].header) : module(backends[i].module)) &&
            library(backends[i].dynamic, backends[i].library, backends[i].module))
            define(backends[i].enable);
    }
    if (module("liburing-ffi") && has_header("liburing.h")) define("HAVE_LIBURING_H");
    if ((dbus = module("dbus-1"))) {
        define("HAVE_DBUS_DBUS_H");
        define("HAVE_FCITX");
        add_source("core/linux", "SDL_fcitx");
        add_source("core/linux", "SDL_system_theme");
    }
    if ((ibus = module("ibus-1.0"))) define("HAVE_IBUS_IBUS_H");
    if (dbus || ibus) define("SDL_USE_IME");

    fputs("#endif\n", config);
    if (fclose(config) != 0) fail("cannot write SDL_build_config.h");
    if (!run("for name in build_config wayland include; do echo \"include-dir SDL3 $CABIN_OUT_DIR/$name\"; done "
             ">>\"$CABIN_RESULT_FILE\" && "
             "echo \"rerun-if-changed $CABIN_MANIFEST_DIR/wayland-protocols\" >>\"$CABIN_RESULT_FILE\""))
        fail("cannot write the result");
    return 0;
}
