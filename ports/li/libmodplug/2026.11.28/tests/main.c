#include <libmodplug/modplug.h>

#include <stdio.h>
#include <string.h>

/* A 4-channel ProTracker module: one 64-row pattern, order list [0], and one
 * looping 32-byte square wave.  Row 0 plays C-2 on channel 0; row 0 plays E-2
 * on channel 1. */
enum { module_size = 1084 + 64 * 4 * 4 + 32 };

static void build_module(unsigned char* m)
{
	memset(m, 0, module_size);
	memcpy(m, "libmodplug test", 15);
	m[20 + 22 + 1] = 16;         /* sample 1: 16 words long */
	m[20 + 22 + 3] = 64;         /* volume 64 */
	m[20 + 22 + 7] = 16;         /* loop length 16 words */
	m[950] = 1;                  /* song length */
	memcpy(m + 1080, "M.K.", 4);
	m[1084] = 0x01; m[1085] = 0xAC; m[1086] = 0x10; /* C-2, sample 1 */
	m[1088] = 0x01; m[1089] = 0x53; m[1090] = 0x10;
	memset(m + 1084 + 1024, 0x40, 16);
	memset(m + 1084 + 1024 + 16, 0xC0, 16);
}

static unsigned long fnv1a(unsigned long h, const unsigned char* p, int n)
{
	int i;
	for (i = 0; i < n; i++)
		h = ((h ^ p[i]) * 16777619UL) & 0xFFFFFFFFUL;
	return h;
}

static int failures;
#define CHECK(cond) \
	do { if (!(cond)) { printf("FAILED line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main(void)
{
	unsigned char module[module_size];
	static unsigned char pcm[4096];
	ModPlug_Settings s;
	ModPlugFile* f;
	ModPlugNote* notes;
	unsigned int rows = 0;
	unsigned long sum = 2166136261UL, total = 0;
	int n;

	build_module(module);

	ModPlug_GetSettings(&s);
	s.mFlags = 0;
	s.mChannels = 2;
	s.mBits = 16;
	s.mFrequency = 44100;
	s.mResamplingMode = MODPLUG_RESAMPLE_LINEAR;
	s.mLoopCount = 0;
	ModPlug_SetSettings(&s);

	f = ModPlug_Load(module, module_size);
	CHECK(f != NULL);
	if (!f)
		return 1;
	CHECK(strcmp(ModPlug_GetName(f), "libmodplug test") == 0);
	CHECK(ModPlug_NumChannels(f) == 4);
	CHECK(ModPlug_NumPatterns(f) == 1);
	CHECK(ModPlug_GetLength(f) == 8000);
	CHECK(ModPlug_GetCurrentSpeed(f) == 6);
	CHECK(ModPlug_GetCurrentTempo(f) == 125);

	notes = ModPlug_GetPattern(f, 0, &rows);
	CHECK(notes != NULL && rows == 64);
	if (notes) {
		CHECK(notes[0].Note == 61 && notes[0].Instrument == 1); /* C-2 */
		CHECK(notes[1].Note == 65 && notes[1].Instrument == 1); /* E-2 */
	}

	while ((n = ModPlug_Read(f, pcm, sizeof pcm)) > 0) {
		sum = fnv1a(sum, pcm, n);
		total += n;
	}
	CHECK(total == 1376256UL);
	CHECK(sum == 3588624945UL);
	ModPlug_Unload(f);

	CHECK(ModPlug_Load(module, 100) == NULL);

	if (failures)
		return 1;
	puts("ok");
	return 0;
}
