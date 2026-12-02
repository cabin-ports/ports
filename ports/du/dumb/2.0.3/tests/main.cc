// The C++ consumer: the C consumer's in-memory 4-channel ProTracker module
// (one pattern playing a looped square-wave sample, and an unlooped sample
// that the renderer pads by LPC prediction), read through
// dumbfile_open_memory and dumb_read_mod; its tags, order count and computed
// length; the pitch of 4096 rendered stereo frames; and a truncated copy that
// the loader rejects.
#include <dumb.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr std::size_t kHeader = 1084;        // title, 31 samples, orders, "M.K."
constexpr std::size_t kPattern = 64 * 4 * 4; // 64 rows of 4 channels
constexpr std::size_t kSample = 32;
constexpr long kFrames = 4096;

bool ok = true;

void check(bool pass, const char *what) {
    if (!pass) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ok = false;
    }
}

std::vector<char> build_mod() {
    std::vector<char> mod(kHeader + kPattern + 2 * kSample, 0);
    std::memcpy(mod.data(), "cabin", 5);
    char *sample1 = mod.data() + 20;
    sample1[23] = kSample / 2; // length in words
    sample1[25] = 64;          // volume
    sample1[29] = kSample / 2; // loop length in words, from 0
    char *sample2 = mod.data() + 50;
    sample2[23] = kSample / 2;
    sample2[25] = 64;
    mod[950] = 1; // song length: order 0 plays pattern 0
    std::memcpy(mod.data() + 1080, "M.K.", 4);
    // Row 0, channel 0: sample 1 at period 428.
    mod[kHeader + 0] = 0x01;
    mod[kHeader + 1] = static_cast<char>(0xAC);
    mod[kHeader + 2] = 0x10;
    char *data = mod.data() + kHeader + kPattern;
    for (std::size_t i = 0; i < kSample; ++i) {
        data[i] = i < kSample / 2 ? 64 : -64;
        data[kSample + i] = static_cast<char>(static_cast<int>(i) * 8 - 128);
    }
    return mod;
}

std::string tag(DUH *duh, const char *key) {
    const char *value = duh_get_tag(duh, key);
    return value ? value : "";
}

} // namespace

int main() {
    const std::vector<char> mod = build_mod();

    DUMBFILE *f = dumbfile_open_memory(mod.data(), mod.size());
    check(f != nullptr, "dumbfile_open_memory");
    DUH *duh = dumb_read_mod(f, 0);
    check(duh != nullptr, "dumb_read_mod");
    if (!duh)
        return 1;

    check(tag(duh, "TITLE") == "cabin", "TITLE tag");
    check(tag(duh, "FORMAT") == "MOD", "FORMAT tag");
    check(dumb_it_sd_get_n_orders(duh_get_it_sigdata(duh)) == 1, "order count");
    // 64 rows of 6 ticks at the MOD default of 125 BPM, each tick 1310/65536 s.
    check(duh_get_length(duh) == 64 * 6 * 1310, "length");

    DUH_SIGRENDERER *sr = duh_start_sigrenderer(duh, 0, 2, 0);
    check(sr != nullptr, "duh_start_sigrenderer");
    sample_t **buffer = nullptr;
    long buffer_size = 0;
    std::vector<short> out(2 * kFrames);
    long rendered = duh_render_int(sr, &buffer, &buffer_size, 16, 0, 1.0f,
                                   65536.0f / 44100.0f, kFrames, out.data());
    check(rendered == kFrames, "frames rendered");
    // Period 428 plays the 32-byte loop at 3546895 / 428 / 32 = 259 Hz: 24
    // cycles, so 48 sign changes, in 4096 frames at 44100 Hz.
    int changes = 0, last = 0;
    for (long i = 0; i < kFrames; ++i) {
        int sign = (out[2 * i] > 0) - (out[2 * i] < 0);
        if (sign && last && sign != last)
            ++changes;
        if (sign)
            last = sign;
    }
    check(changes == 48, "square wave pitch");
    destroy_sample_buffer(buffer);
    duh_end_sigrenderer(sr);
    unload_duh(duh);
    dumbfile_close(f);

    // Half of the pattern data is missing.
    f = dumbfile_open_memory(mod.data(), kHeader + kPattern / 2);
    check(f != nullptr, "dumbfile_open_memory (truncated)");
    duh = dumb_read_mod(f, 0);
    check(duh == nullptr, "truncated module rejected");
    unload_duh(duh);
    dumbfile_close(f);

    if (!ok)
        return 1;
    std::puts("dumb C++ consumer OK");
    return 0;
}
