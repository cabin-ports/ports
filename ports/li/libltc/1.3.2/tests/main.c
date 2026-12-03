/* The C consumer: the encoder's audio for a known timecode decodes back to
   the frames and sample offsets of upstream's own expected output
   (tests/expect_48k_2sec.txt), and the frame helpers step and convert
   timecodes, including the midnight date rollover. */
#include <ltc.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int ok = 1;

static void check(int pass, const char *what) {
    if (!pass) {
        fprintf(stderr, "FAIL: %s\n", what);
        ok = 0;
    }
}

static void round_trip(void) {
    enum { FRAMES = 50, SAMPLES_PER_FRAME = 1920 };
    ltcsnd_sample_t *audio = malloc((size_t)FRAMES * SAMPLES_PER_FRAME);
    LTCEncoder *encoder = ltc_encoder_create(1, 1, LTC_TV_525_60, LTC_USE_DATE);
    LTCDecoder *decoder = ltc_decoder_create(SAMPLES_PER_FRAME, 32);
    SMPTETimecode start;
    size_t total = 0;
    int i, read = 0;
    LTCFrameExt frame;

    if (audio == NULL || encoder == NULL || decoder == NULL) {
        check(0, "allocate the encoder, the decoder and the audio buffer");
        return;
    }

    /* As upstream's tests/ltcencode.c configures it. */
    ltc_encoder_set_buffersize(encoder, 48000, 25);
    ltc_encoder_reinit(encoder, 48000, 25, LTC_TV_625_50, LTC_USE_DATE);
    ltc_encoder_set_filter(encoder, 25.0);
    ltc_encoder_set_volume(encoder, -18.0);

    memset(&start, 0, sizeof start);
    strcpy(start.timezone, "+0100");
    start.years = 8;
    start.months = 12;
    start.days = 31;
    start.hours = 23;
    start.mins = 59;
    start.secs = 59;
    ltc_encoder_set_timecode(encoder, &start);

    for (i = 0; i < FRAMES; i++) {
        ltcsnd_sample_t *buf;
        int len;
        ltc_encoder_encode_frame(encoder);
        len = ltc_encoder_get_bufferptr(encoder, &buf, 1);
        check(len == SAMPLES_PER_FRAME, "a frame is 1920 samples at 48 kHz and 25 fps");
        if (len != SAMPLES_PER_FRAME) {
            goto done;
        }
        memcpy(audio + total, buf, (size_t)len);
        total += (size_t)len;
        ltc_encoder_inc_timecode(encoder);
    }
    check(total == (size_t)FRAMES * SAMPLES_PER_FRAME, "50 frames are 96000 samples");

    /* In chunks, as upstream's tests/ltcdecode.c does: the queue holds 32 frames. */
    for (i = 0; i < FRAMES; i++) {
        ltc_decoder_write(decoder, audio + (size_t)i * SAMPLES_PER_FRAME, SAMPLES_PER_FRAME,
                          (ltc_off_t)i * SAMPLES_PER_FRAME);
        while (ltc_decoder_read(decoder, &frame)) {
            SMPTETimecode st;
            /* Frames 0..24 are second 23:59:59 of 2008-12-31, then midnight. */
            int midnight = read >= 25;
            int f = midnight ? read - 25 : read;
            ltc_frame_to_time(&st, &frame.ltc, LTC_USE_DATE);
            check(strcmp(st.timezone, "+0100") == 0 && st.years == (midnight ? 9 : 8) &&
                      st.months == (midnight ? 1 : 12) && st.days == (midnight ? 1 : 31) &&
                      st.hours == (midnight ? 0 : 23) && st.mins == (midnight ? 0 : 59) &&
                      st.secs == (midnight ? 0 : 59) && st.frame == f,
                  "decoded timecode");
            check(frame.off_start == (ltc_off_t)read * SAMPLES_PER_FRAME &&
                      frame.off_end == frame.off_start + SAMPLES_PER_FRAME - 1,
                  "decoded sample offsets");
            check(!frame.reverse, "forward playback");
            read++;
        }
    }
    /* The last frame stays in the decoder until the next sync word. */
    check(read == FRAMES - 1, "49 of the 50 frames decode");

done:
    ltc_decoder_free(decoder);
    ltc_encoder_free(encoder);
    free(audio);
}

static void conversion(void) {
    SMPTETimecode in, out;
    LTCFrame frame;

    ltc_frame_reset(&frame);
    memset(&in, 0, sizeof in);
    strcpy(in.timezone, "-0530");
    in.years = 99;
    in.months = 12;
    in.days = 31;
    in.hours = 23;
    in.mins = 59;
    in.secs = 59;
    in.frame = 24;

    ltc_time_to_frame(&frame, &in, LTC_TV_625_50, LTC_USE_DATE);
    check(frame.hours_tens == 2 && frame.hours_units == 3 && frame.mins_tens == 5 &&
              frame.secs_tens == 5 && frame.frame_tens == 2 && frame.frame_units == 4,
          "time to BCD frame fields");
    ltc_frame_to_time(&out, &frame, LTC_USE_DATE);
    check(strcmp(out.timezone, "-0530") == 0 && out.years == 99 && out.months == 12 &&
              out.days == 31 && out.hours == 23 && out.mins == 59 && out.secs == 59 &&
              out.frame == 24,
          "BCD frame fields back to the same time");

    check(ltc_frame_increment(&frame, 25, LTC_TV_625_50, LTC_USE_DATE) == 1,
          "incrementing past 24 hours reports the wrap");
    ltc_frame_to_time(&out, &frame, LTC_USE_DATE);
    check(out.years == 0 && out.months == 1 && out.days == 1 && out.hours == 0 &&
              out.mins == 0 && out.secs == 0 && out.frame == 0,
          "the wrap rolls the date over to 2000-01-01");

    check(ltc_frame_decrement(&frame, 25, LTC_TV_625_50, LTC_USE_DATE) == 1,
          "decrementing before midnight reports the wrap");
    ltc_frame_to_time(&out, &frame, LTC_USE_DATE);
    check(out.years == 99 && out.months == 12 && out.days == 31 && out.hours == 23 &&
              out.mins == 59 && out.secs == 59 && out.frame == 24,
          "the decrement restores the last frame of 1999");

    ltc_frame_reset(&frame);
    ltc_frame_to_time(&out, &frame, 0);
    check(out.hours == 0 && out.mins == 0 && out.secs == 0 && out.frame == 0 &&
              frame.sync_word != 0,
          "a reset frame is zero time with its sync word set");
}

int main(void) {
    check(strcmp(LIBLTC_VERSION, "1.3.2") == 0 && LIBLTC_VERSION_MAJOR == 1 &&
              LIBLTC_VERSION_MINOR == 3 && LIBLTC_VERSION_MICRO == 2,
          "the version is 1.3.2");
    round_trip();
    conversion();
    if (ok) {
        puts("ok");
    }
    return ok ? 0 : 1;
}
