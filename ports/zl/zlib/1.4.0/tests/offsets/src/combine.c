#if defined(__linux__) && !defined(__ANDROID__) && !defined(_FILE_OFFSET_BITS)
#define _FILE_OFFSET_BITS 64
#endif
#include <zlib.h>

#if defined(__linux__) && !defined(__ANDROID__)
#include <sys/types.h>
#define BLOCKS (sizeof(off_t) > 4 ? 65552LL : 1)
#else
#define BLOCKS 1
#endif

int check_combine(void) {
    const Bytef one = 1;
    const uLong sum = adler32(1, &one, 1);
    // Appending a multiple of 65521 zeros leaves Adler-32 unchanged.
    // 65552 blocks put the length just past 4 GiB without allocating a buffer.
    return adler32_combine(sum, 1, BLOCKS * 65521) != sum;
}
