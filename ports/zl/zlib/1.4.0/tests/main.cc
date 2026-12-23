// Round-trips a buffer through compress2/uncompress and checks the
// linked library reports the version the headers were built against.
#include <zlib.h>

#include <cstdio>
#include <cstring>

#if defined(__linux__) && !defined(__ANDROID__)
#include <fcntl.h>
#include <unistd.h>
#ifdef O_CLOEXEC
static bool check_cloexec(const char* mode, bool expected) {
    // In this single-threaded process the next open reuses the lowest free fd.
    int fd = open("/dev/null", O_RDONLY);
    if (fd < 0 || close(fd) != 0) return false;
    gzFile file = gzopen("/dev/null", mode);
    if (!file) return false;
    int flags = fcntl(fd, F_GETFD);
    return gzclose(file) == Z_OK && flags >= 0 && ((flags & FD_CLOEXEC) != 0) == expected;
}
#endif
#endif

int main() {
#if defined(__linux__) && !defined(__ANDROID__) && defined(O_CLOEXEC)
    if (!check_cloexec("r", false) || !check_cloexec("re", true)) return 1;
#endif
    if (std::strcmp(zlibVersion(), ZLIB_VERSION) != 0) {
        std::fprintf(stderr, "header %s, library %s\n", ZLIB_VERSION, zlibVersion());
        return 1;
    }
    const char text[] = "Cabin consumes cabin-ports/zlib from the registry.";
    unsigned char packed[128];
    uLongf packed_len = sizeof packed;
    if (compress2(packed, &packed_len, reinterpret_cast<const Bytef*>(text), sizeof text,
                  Z_BEST_COMPRESSION) != Z_OK) {
        return 1;
    }
    char unpacked[sizeof text];
    uLongf unpacked_len = sizeof unpacked;
    if (uncompress(reinterpret_cast<Bytef*>(unpacked), &unpacked_len, packed, packed_len) != Z_OK) {
        return 1;
    }
    return unpacked_len == sizeof text && std::memcmp(unpacked, text, sizeof text) == 0 ? 0 : 1;
}
