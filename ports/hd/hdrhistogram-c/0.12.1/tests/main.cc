#include <hdr/hdr_histogram.h>
#include <hdr/hdr_histogram_log.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define CHECK(c)                                              \
    do {                                                      \
        if (!(c)) {                                           \
            std::fprintf(stderr, "failed: %s\n", #c);         \
            return 1;                                         \
        }                                                     \
    } while (0)

int main() {
    hdr_histogram* h = NULL;
    CHECK(hdr_init(1, 3600000000LL, 3, &h) == 0);
    for (int v = 1; v <= 100; ++v) CHECK(hdr_record_value(h, v));
    CHECK(hdr_total_count(h) == 100);
    CHECK(hdr_min(h) == 1);
    CHECK(hdr_max(h) == 100);
    CHECK(hdr_value_at_percentile(h, 50.0) == 50);
    CHECK(hdr_value_at_percentile(h, 99.0) == 99);
    CHECK(std::fabs(hdr_mean(h) - 50.5) < 1e-9);

    // The log codec compresses through zlib.
    char* encoded = NULL;
    CHECK(hdr_log_encode(h, &encoded) == 0);
    hdr_histogram* decoded = NULL;
    CHECK(hdr_log_decode(&decoded, encoded, std::strlen(encoded)) == 0);
    CHECK(hdr_total_count(decoded) == 100);
    CHECK(hdr_max(decoded) == 100);
    CHECK(hdr_value_at_percentile(decoded, 99.0) == 99);

    std::free(encoded);
    hdr_close(decoded);
    hdr_close(h);
    return 0;
}
