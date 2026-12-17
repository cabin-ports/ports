#include <xmp.h>

#include <stdio.h>
#include <string.h>

/* A 4-channel ProTracker module: one 64-row pattern, order list [0] and one
 * looping 32-byte square wave named "wave".  Row 0 plays C-3 on channel 0 at
 * volume 32; row 8 sets the speed to 3. */
enum { module_size = 1084 + 64 * 4 * 4 + 32 };

static void build_module(unsigned char *m)
{
	memset(m, 0, module_size);
	memcpy(m, "cabin-ports C", 13);
	memcpy(m + 20, "wave", 4);
	m[20 + 22 + 1] = 16; /* sample 1: 16 words long */
	m[20 + 22 + 3] = 64; /* volume 64 */
	m[20 + 22 + 7] = 16; /* loop length 16 words */
	m[950] = 1;          /* song length */
	memcpy(m + 1080, "M.K.", 4);
	m[1084] = 0x00; m[1085] = 0xD6; m[1086] = 0x1C; m[1087] = 0x20; /* C-3, sample 1, volume 32 */
	m[1084 + 8 * 16 + 2] = 0x0F; m[1084 + 8 * 16 + 3] = 0x03;       /* row 8: speed 3 */
	memset(m + 1084 + 1024, 0x40, 16);
	memset(m + 1084 + 1024 + 16, 0xC0, 16);
}

static int failures;
#define CHECK(cond) \
	do { if (!(cond)) { printf("FAILED line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main(void)
{
	unsigned char module[module_size];
	struct xmp_test_info ti;
	struct xmp_module_info mi;
	struct xmp_frame_info fi;
	const char *const *formats;
	xmp_context ctx;
	int i, nonzero, frames;

	build_module(module);

	CHECK(XMP_VERCODE == 0x040704);
	CHECK(xmp_vercode == 0x040704);
	CHECK(strcmp(xmp_version, "4.7.4") == 0);

	formats = xmp_get_format_list();
	CHECK(formats != NULL && formats[0] != NULL);
	for (i = 0; formats[i] != NULL && strcmp(formats[i], "Amiga Protracker/Compatible") != 0; i++)
		;
	CHECK(formats[i] != NULL);

	CHECK(xmp_test_module_from_memory(module, module_size, &ti) == 0);
	CHECK(strcmp(ti.name, "cabin-ports C") == 0);
	CHECK(strcmp(ti.type, "Amiga Protracker/Compatible") == 0);

	ctx = xmp_create_context();
	CHECK(ctx != NULL);
	CHECK(xmp_load_module_from_memory(ctx, module, module_size) == 0);
	xmp_get_module_info(ctx, &mi);
	CHECK(memcmp(mi.md5, "\x7d\x7e\x85\x05\x7e\xae\xf6\x13"
	                     "\x13\x8e\xf9\x47\x6f\xf4\x39\x82", sizeof mi.md5) == 0);
	CHECK(strcmp(mi.mod->name, "cabin-ports C") == 0);
	CHECK(mi.mod->chn == 4);
	CHECK(mi.mod->pat == 1);
	CHECK(mi.mod->len == 1);
	CHECK(mi.mod->spd == 6);
	CHECK(mi.mod->bpm == 125);
	CHECK(mi.mod->smp == 31);
	CHECK(strcmp(mi.mod->xxi[0].name, "wave") == 0);

	CHECK(xmp_start_player(ctx, 44100, 0) == 0);
	CHECK(xmp_play_frame(ctx) == 0);
	xmp_get_frame_info(ctx, &fi);
	CHECK(fi.pos == 0 && fi.row == 0 && fi.num_rows == 64);
	CHECK(fi.speed == 6 && fi.bpm == 125);
	nonzero = 0;
	for (i = 0; i < fi.buffer_size / 2; i++)
		if (((short *)fi.buffer)[i] != 0)
			nonzero++;
	CHECK(fi.buffer_size == 3528 && fi.total_time == 4320);
	CHECK(nonzero > 0);

	for (frames = 1; frames < 20; frames++)
		CHECK(xmp_play_frame(ctx) == 0);
	xmp_get_frame_info(ctx, &fi);
	CHECK(fi.row == 3 && fi.speed == 6);

	xmp_end_player(ctx);
	xmp_release_module(ctx);
	xmp_free_context(ctx);

	if (failures)
		return 1;
	puts("libxmp ok");
	return 0;
}
