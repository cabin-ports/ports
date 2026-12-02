/* The C consumer: a 4-channel ProTracker module built in memory (one
   pattern playing a looped square-wave sample, and an unlooped sample that
   the renderer pads by LPC prediction), read through dumbfile_open_memory
   and dumb_read_mod; its tags, order count and computed length; the pitch of
   4096 rendered stereo frames; and a truncated copy that the loader
   rejects. */
#include <dumb.h>

#include <stdio.h>
#include <string.h>

enum {
    HEADER = 1084,         /* title, 31 sample headers, orders, "M.K." */
    PATTERN = 64 * 4 * 4,  /* 64 rows of 4 channels, 4 bytes per note */
    SAMPLE = 32,
    MOD_SIZE = HEADER + PATTERN + 2 * SAMPLE,
    FRAMES = 4096
};

static int ok = 1;

static void check(int pass, const char *what) {
    if (!pass) {
        fprintf(stderr, "FAIL: %s\n", what);
        ok = 0;
    }
}

static void build_mod(unsigned char *mod) {
    unsigned char *sample1 = mod + 20;
    unsigned char *sample2 = mod + 50;
    unsigned char *row0 = mod + HEADER;
    unsigned char *data = mod + HEADER + PATTERN;
    int i;

    memset(mod, 0, MOD_SIZE);
    memcpy(mod, "cabin", 5);
    sample1[23] = SAMPLE / 2; /* length in words */
    sample1[25] = 64;         /* volume */
    sample1[29] = SAMPLE / 2; /* loop length in words, from 0 */
    sample2[23] = SAMPLE / 2;
    sample2[25] = 64;
    mod[950] = 1; /* song length: order 0 plays pattern 0 */
    memcpy(mod + 1080, "M.K.", 4);
    /* Row 0, channel 0: sample 1 at period 428. */
    row0[0] = 0x01;
    row0[1] = 0xAC;
    row0[2] = 0x10;
    for (i = 0; i < SAMPLE; i++) {
        data[i] = (unsigned char)(i < SAMPLE / 2 ? 64 : -64);
        data[SAMPLE + i] = (unsigned char)(i * 8 - 128);
    }
}

int main(void) {
    static unsigned char mod[MOD_SIZE];
    static short out[2 * FRAMES];
    DUMBFILE *f;
    DUH *duh;
    DUMB_IT_SIGDATA *sd;
    DUH_SIGRENDERER *sr;
    sample_t **buffer = NULL;
    long buffer_size = 0;
    long rendered;
    const char *tag;
    int changes = 0, last = 0, i;

    build_mod(mod);

    f = dumbfile_open_memory((const char *)mod, MOD_SIZE);
    check(f != NULL, "dumbfile_open_memory");
    duh = dumb_read_mod(f, 0);
    check(duh != NULL, "dumb_read_mod");
    if (!duh)
        return 1;

    tag = duh_get_tag(duh, "TITLE");
    check(tag && strcmp(tag, "cabin") == 0, "TITLE tag");
    tag = duh_get_tag(duh, "FORMAT");
    check(tag && strcmp(tag, "MOD") == 0, "FORMAT tag");

    sd = duh_get_it_sigdata(duh);
    check(sd != NULL, "duh_get_it_sigdata");
    check(dumb_it_sd_get_n_orders(sd) == 1, "order count");
    /* 64 rows of 6 ticks at the MOD default of 125 BPM, each tick 1310/65536
       s. */
    check(duh_get_length(duh) == 64 * 6 * 1310, "length");

    sr = duh_start_sigrenderer(duh, 0, 2, 0);
    check(sr != NULL, "duh_start_sigrenderer");
    rendered = duh_render_int(sr, &buffer, &buffer_size, 16, 0, 1.0f,
                              65536.0f / 44100.0f, FRAMES, out);
    check(rendered == FRAMES, "frames rendered");
    /* Period 428 plays the 32-byte loop at 3546895 / 428 / 32 = 259 Hz: 24
       cycles, so 48 sign changes, in 4096 frames at 44100 Hz. */
    for (i = 0; i < FRAMES; i++) {
        int sign = (out[2 * i] > 0) - (out[2 * i] < 0);
        if (sign && last && sign != last)
            changes++;
        if (sign)
            last = sign;
    }
    check(changes == 48, "square wave pitch");
    destroy_sample_buffer(buffer);
    duh_end_sigrenderer(sr);
    unload_duh(duh);
    dumbfile_close(f);

    /* Half of the pattern data is missing. */
    f = dumbfile_open_memory((const char *)mod, HEADER + PATTERN / 2);
    check(f != NULL, "dumbfile_open_memory (truncated)");
    duh = dumb_read_mod(f, 0);
    check(duh == NULL, "truncated module rejected");
    unload_duh(duh);
    dumbfile_close(f);

    if (!ok)
        return 1;
    puts("dumb C consumer OK");
    return 0;
}
