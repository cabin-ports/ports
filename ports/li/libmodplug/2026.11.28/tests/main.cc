#include <libmodplug/stdafx.h>
#include <libmodplug/sndfile.h>
#include <libmodplug/it_defs.h>
#include <libmodplug/modplug.h>

#include <cstdio>
#include <cstring>
#include <vector>

// A 4-channel ProTracker module with one 64-row pattern and an order list of
// [0, 0].  Sample 1 is a looping 32-byte ramp named "ramp"; row 0 plays C-3 on
// channel 2 at half volume, row 8 sets speed 3.
static std::vector<unsigned char> build_module()
{
	std::vector<unsigned char> m(1084 + 64 * 4 * 4 + 32, 0);
	std::memcpy(&m[0], "cabin-ports C++", 15);
	std::memcpy(&m[20], "ramp", 4);
	m[20 + 22 + 1] = 16;   // 16 words long
	m[20 + 22 + 3] = 64;   // volume 64
	m[20 + 22 + 7] = 16;   // loop length 16 words
	m[950] = 2;            // song length
	std::memcpy(&m[1080], "M.K.", 4);
	const int row0_ch2 = 1084 + 2 * 4;
	m[row0_ch2] = 0x00; m[row0_ch2 + 1] = 0xD6; m[row0_ch2 + 2] = 0x1C; m[row0_ch2 + 3] = 0x20; // C-3, sample 1, volume 32
	const int row8_ch0 = 1084 + 8 * 16;
	m[row8_ch0 + 2] = 0x0F; m[row8_ch0 + 3] = 0x03;                                             // speed 3
	for (int i = 0; i < 32; i++)
		m[1084 + 1024 + i] = static_cast<unsigned char>(i * 8 - 128);
	return m;
}

static int failures;
#define CHECK(cond) \
	do { if (!(cond)) { std::printf("FAILED line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main()
{
	const std::vector<unsigned char> module = build_module();

	ModPlug_Settings s;
	ModPlug_GetSettings(&s);
	s.mFlags = 0;
	s.mChannels = 1;
	s.mBits = 8;
	s.mFrequency = 22050;
	s.mResamplingMode = MODPLUG_RESAMPLE_NEAREST;
	s.mLoopCount = 0;
	ModPlug_SetSettings(&s);

	ModPlugFile* f = ModPlug_Load(&module[0], static_cast<int>(module.size()));
	CHECK(f != 0);
	if (!f)
		return 1;
	CHECK(std::strcmp(ModPlug_GetName(f), "cabin-ports C++") == 0);
	CHECK(ModPlug_NumChannels(f) == 4);
	CHECK(ModPlug_NumPatterns(f) == 2);
	char sample_name[32] = "";
	ModPlug_SampleName(f, 1, sample_name);
	CHECK(std::strcmp(sample_name, "ramp") == 0);

	unsigned char pcm[1024];
	unsigned long sum = 2166136261UL;
	unsigned long total = 0;
	int n;
	while ((n = ModPlug_Read(f, pcm, sizeof pcm)) > 0) {
		for (int i = 0; i < n; i++)
			sum = ((sum ^ pcm[i]) * 16777619UL) & 0xFFFFFFFFUL;
		total += static_cast<unsigned long>(n);
	}
	CHECK(total == 182272UL);
	CHECK(sum == 441272139UL);

	ModPlug_Seek(f, 0);
	CHECK(ModPlug_Read(f, pcm, sizeof pcm) == static_cast<int>(sizeof pcm));
	ModPlug_Unload(f);

	CHECK(ModPlug_Load(&module[0], 1083) == 0);

	if (failures)
		return 1;
	std::puts("ok");
	return 0;
}
