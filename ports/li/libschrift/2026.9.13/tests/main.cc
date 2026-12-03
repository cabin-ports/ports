/* A minimal TrueType font is assembled in memory (units per em 1024; glyph 1
 * is a 512-unit square, 'A' and U+1F600 map to it) and loaded with
 * sft_loadmem from C++ (schrift.h declares extern "C"); every expected
 * value follows from the scale 64 / 1024 = 1/16 and is exact. */
#include <schrift.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

static int failures = 0;

static void check(int ok, int line, const char *what)
{
    if (!ok) {
        fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
        ++failures;
    }
}

#define CHECK(expr) check((expr), __LINE__, #expr)

static uint8_t font[512];
static size_t pos, tstart[7];
static size_t enc_off, groups_off, pairs_off;

static void u8(unsigned v) { font[pos++] = (uint8_t) v; }
static void u16(unsigned v) { u8(v >> 8); u8(v); }
static void u32(unsigned long v) { u16((unsigned) (v >> 16)); u16((unsigned) v); }

static void begin(int i, const char *tag)
{
    size_t rec = 12 + 16 * (size_t) i;
    memcpy(font + rec, tag, 4);
    tstart[i] = pos;
    font[rec + 8] = 0;
    font[rec + 9] = 0;
    font[rec + 10] = (uint8_t) (pos >> 8);
    font[rec + 11] = (uint8_t) pos;
}

static void end(int i)
{
    font[12 + 16 * (size_t) i + 15] = (uint8_t) (pos - tstart[i]);
}

/* Tables in tag order, as the directory is binary-searched. */
static size_t build_font(void)
{
    int i;
    memset(font, 0, sizeof font);
    pos = 0;
    u32(0x00010000);
    u16(7);
    u16(64);
    u16(2);
    u16(48);
    pos = 12 + 16 * 7;

    begin(0, "cmap");
    u16(0);
    u16(2);
    u16(3); /* platform 3, encoding 1: BMP, format 6 */
    u16(1);
    u32(20);
    u16(3); /* platform 3, encoding 10: full repertoire, format 12 */
    enc_off = pos;
    u16(10);
    u32(34);
    u16(6); /* format 6: 'A' -> glyph 1, 'B' -> glyph 0 */
    u16(14);
    u16(0);
    u16(0x41);
    u16(2);
    u16(1);
    u16(0);
    u16(12); /* format 12: two groups, 'A' and U+1F600 -> glyph 1 */
    u16(0);
    u32(40);
    u32(0);
    groups_off = pos;
    u32(2);
    u32(0x41);
    u32(0x41);
    u32(1);
    u32(0x1F600);
    u32(0x1F600);
    u32(1);
    end(0);

    begin(1, "glyf"); /* glyph 1: one contour, (0,0) (512,0) (512,512) (0,512) */
    u16(1);
    u16(0);
    u16(0);
    u16(512);
    u16(512);
    u16(3);
    u16(0);
    for (i = 0; i < 4; ++i)
        u8(1);
    u16(0);
    u16(512);
    u16(0);
    u16((unsigned) -512);
    u16(0);
    u16(0);
    u16(512);
    u16(0);
    end(1);

    begin(2, "head");
    u32(0x00010000);
    u32(0);
    u32(0);
    u32(0x5F0F3CF5);
    u16(0);
    u16(1024); /* unitsPerEm */
    pos += 16;
    u16(0);
    u16(0);
    u16(512);
    u16(512);
    u16(0);
    u16(8);
    u16(2);
    u16(0); /* indexToLocFormat: short */
    u16(0);
    end(2);

    begin(3, "hhea");
    u32(0x00010000);
    u16(896);
    u16((unsigned) -128);
    u16(64);
    pos += 22;
    u16(0);
    u16(2); /* numberOfHMetrics */
    end(3);

    begin(4, "hmtx");
    u16(512);
    u16(0);
    u16(640);
    u16(32);
    end(4);

    begin(5, "kern");
    u16(0);
    u16(1);
    u16(0);
    u16(26);
    u16(1); /* format 0, horizontal */
    pairs_off = pos;
    u16(2);
    u16(12);
    u16(1);
    u16(0);
    u16(0); /* (0,1) -> +32, (1,1) -> -64, sorted by pair */
    u16(1);
    u16(32);
    u16(1);
    u16(1);
    u16((unsigned) -64);
    end(5);

    begin(6, "loca"); /* glyph 0 is empty */
    u16(0);
    u16(0);
    u16(17);
    end(6);
    return pos;
}

int main(void)
{
    static uint8_t variant[512];
    uint8_t pixels[34 * 33];
    size_t len = build_font();
    SFT_Font *f;
    SFT sft;
    SFT_LMetrics lm;
    SFT_GMetrics gm;
    SFT_Kerning k;
    SFT_Image img;
    SFT_Glyph g;
    int x, y, interior;

    CHECK(strcmp(sft_version(), "0.10.2") == 0);

    CHECK(sft_loadmem(font, 100) == NULL); /* cut inside the table directory */
    memset(variant, 0, 12);
    CHECK(sft_loadmem(variant, 12) == NULL);

    f = sft_loadmem(font, len);
    CHECK(f != NULL);
    if (!f)
        return 1;
    memset(&sft, 0, sizeof sft);
    sft.font = f;
    sft.xScale = sft.yScale = 64;
    sft.flags = SFT_DOWNWARD_Y;

    CHECK(sft_lmetrics(&sft, &lm) == 0);
    CHECK(lm.ascender == 56.0 && lm.descender == -8.0 && lm.lineGap == 4.0);

    CHECK(sft_lookup(&sft, 'A', &g) == 0 && g == 1);
    CHECK(sft_lookup(&sft, 'B', &g) == 0 && g == 0);
    CHECK(sft_lookup(&sft, 0x1F600, &g) == 0 && g == 1);

    CHECK(sft_gmetrics(&sft, 1, &gm) == 0);
    CHECK(gm.advanceWidth == 40.0 && gm.leftSideBearing == 2.0);
    CHECK(gm.minWidth == 33 && gm.minHeight == 33 && gm.yOffset == -32);
    CHECK(sft_gmetrics(&sft, 0, &gm) == 0);
    CHECK(gm.advanceWidth == 32.0 && gm.minWidth == 0 && gm.minHeight == 0);

    CHECK(sft_kerning(&sft, 1, 1, &k) == 0 && k.xShift == -4.0 && k.yShift == 0.0);
    CHECK(sft_kerning(&sft, 0, 1, &k) == 0 && k.xShift == 2.0 && k.yShift == 0.0);
    CHECK(sft_kerning(&sft, 1, 0, &k) == 0 && k.xShift == 0.0 && k.yShift == 0.0);

    /* The square covers pixels 0..31 of the 33x33 bitmap; the last row and
     * column lie on the bounding box's rounded-up edge and stay empty. */
    memset(pixels, 7, sizeof pixels);
    img.pixels = pixels;
    img.width = 33;
    img.height = 33;
    CHECK(sft_render(&sft, 1, img) == 0);
    interior = 1;
    for (y = 0; y < 33; ++y)
        for (x = 0; x < 33; ++x)
            if (pixels[y * 33 + x] != (x < 32 && y < 32 ? 255 : 0))
                interior = 0;
    CHECK(interior);

    /* Shifted half a pixel right, the square straddles columns 0..32. */
    sft.xOffset = 0.5;
    CHECK(sft_gmetrics(&sft, 1, &gm) == 0 && gm.minWidth == 34);
    memset(pixels, 7, sizeof pixels);
    img.width = 34;
    CHECK(sft_render(&sft, 1, img) == 0);
    CHECK(pixels[5 * 34 + 0] == 128 && pixels[5 * 34 + 1] == 255);
    CHECK(pixels[5 * 34 + 32] == 128 && pixels[5 * 34 + 33] == 0);
    CHECK(pixels[32 * 34 + 5] == 0);
    sft.xOffset = 0.0;

    /* Without the format 12 subtable of the second encoding record, format 6
     * answers: BMP only. */
    memcpy(variant, font, len);
    variant[enc_off + 1] = 2;
    sft_freefont(f);
    f = sft_loadmem(variant, len);
    CHECK(f != NULL);
    if (!f)
        return 1;
    sft.font = f;
    CHECK(sft_lookup(&sft, 'A', &g) == 0 && g == 1);
    CHECK(sft_lookup(&sft, 'B', &g) == 0 && g == 0);
    CHECK(sft_lookup(&sft, 0x1F600, &g) == 0 && g == 0);
    sft_freefont(f);

    /* A format 12 group count and a kern pair count that run past the table
     * are rejected rather than read. */
    memcpy(variant, font, len);
    variant[groups_off + 1] = 0xFF;
    f = sft_loadmem(variant, len);
    CHECK(f != NULL);
    if (!f)
        return 1;
    sft.font = f;
    CHECK(sft_lookup(&sft, 'B', &g) == -1);
    sft_freefont(f);

    memcpy(variant, font, len);
    variant[pairs_off] = 0xFF;
    variant[pairs_off + 1] = 0xFF;
    f = sft_loadmem(variant, len);
    CHECK(f != NULL);
    if (!f)
        return 1;
    sft.font = f;
    CHECK(sft_kerning(&sft, 1, 1, &k) == -1);
    sft_freefont(f);

    return failures ? 1 : 0;
}
