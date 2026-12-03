// The C++ consumer through ltc.h's extern "C": a 30 fps encoder, the decoder
// fed through its float entry point, user bits, and the frame helpers.
#include <ltc.h>

#include <cstdio>
#include <cstring>
#include <vector>

static bool ok = true;

static void check(bool pass, const char *what) {
    if (!pass) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ok = false;
    }
}

static void round_trip() {
    const int fps = 30;
    const int samples_per_frame = 44100 / fps;
    LTCEncoder *encoder = ltc_encoder_create(44100, fps, LTC_TV_525_60, 0);
    LTCDecoder *decoder = ltc_decoder_create(samples_per_frame, 16);
    SMPTETimecode start;
    std::memset(&start, 0, sizeof start);
    start.hours = 10;
    start.mins = 20;
    start.secs = 30;
    start.frame = 28;
    ltc_encoder_set_timecode(encoder, &start);
    ltc_encoder_set_user_bits(encoder, 0xA5C3E1F2UL);

    std::vector<float> audio;
    for (int i = 0; i < 6; i++) {
        ltcsnd_sample_t *buf;
        ltc_encoder_encode_frame(encoder);
        int len = ltc_encoder_get_bufferptr(encoder, &buf, 1);
        check(len == samples_per_frame, "a frame is 1470 samples at 44.1 kHz and 30 fps");
        for (int j = 0; j < len; j++) {
            audio.push_back((buf[j] - 128) / 128.0f);
        }
        ltc_encoder_inc_timecode(encoder);
    }
    ltc_decoder_write_float(decoder, audio.data(), audio.size(), 0);

    // Frames 28, 29, 30.. cross into the next second: 28, 29, 0, 1, 2.
    const int secs[] = {30, 30, 31, 31, 31};
    const int frames[] = {28, 29, 0, 1, 2};
    LTCFrameExt frame;
    int read = 0;
    while (ltc_decoder_read(decoder, &frame)) {
        SMPTETimecode st;
        ltc_frame_to_time(&st, &frame.ltc, 0);
        if (read < 5) {
            check(st.hours == 10 && st.mins == 20 && st.secs == secs[read] &&
                      st.frame == frames[read],
                  "decoded timecode");
        }
        check(ltc_frame_get_user_bits(&frame.ltc) == 0xA5C3E1F2UL, "user bits survive the audio");
        check(frame.off_end > frame.off_start, "forward frame span");
        read++;
    }
    check(read == 5, "5 of the 6 frames decode");

    ltc_decoder_free(decoder);
    ltc_encoder_free(encoder);
}

static void helpers() {
    LTCFrame frame;
    ltc_frame_reset(&frame);
    int wrapped = 0;
    for (int i = 0; i < 30 * 60 * 60 * 24; i++) {
        wrapped += ltc_frame_increment(&frame, 30, LTC_TV_525_60, 0);
    }
    check(wrapped == 1, "a day of 30 fps frames wraps once");
    SMPTETimecode st;
    ltc_frame_to_time(&st, &frame, 0);
    check(st.hours == 0 && st.mins == 0 && st.secs == 0 && st.frame == 0, "back at zero");

    check(ltc_frame_decrement(&frame, 30, LTC_TV_525_60, 0) == 1, "decrement wraps backwards");
    ltc_frame_to_time(&st, &frame, 0);
    check(st.hours == 23 && st.mins == 59 && st.secs == 59 && st.frame == 29, "23:59:59:29");
}

int main() {
    round_trip();
    helpers();
    if (ok) {
        std::puts("ok");
    }
    return ok ? 0 : 1;
}
