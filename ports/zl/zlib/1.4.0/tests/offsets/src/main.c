#include <zlib.h>

#if defined(__linux__) && !defined(__ANDROID__) && !defined(_LARGEFILE64_SOURCE)
// Only a 32-bit build would otherwise notice.
#error "zlib's interface define does not reach its consumer"
#endif

int check_combine(void);

int main(void) {
#if defined(__linux__) && !defined(__ANDROID__)
    // With ordinary offsets, gzgetc must carry from -1 back to zero
    // across the entire position stored by the library.
    gzFile input = gzopen("/dev/null", "rb");
    if (!input) return 1;
    int ok = gzungetc('x', input) == 'x' && gzgetc(input) == 'x' && gztell(input) == 0;
    if (gzclose(input) != Z_OK || !ok) return 1;
#endif
    return check_combine();
}
