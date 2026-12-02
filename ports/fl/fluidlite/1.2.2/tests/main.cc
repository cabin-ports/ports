#include <fluidlite.h>

#include <cstdio>
#include <cstring>
#include <vector>

#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) {                                                        \
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__,        \
                   __LINE__, #cond);                                      \
      return 1;                                                           \
    }                                                                     \
  } while (0)

namespace {

const int kFrames = 512;
const int kWaveFrames = 4410;

int render(fluid_synth_t* synth, std::vector<float>& left,
           std::vector<float>& right) {
  left.assign(kFrames, 2.0f);
  right.assign(kFrames, 2.0f);
  return fluid_synth_write_float(synth, kFrames, &left[0], 0, 1, &right[0], 0,
                                 1);
}

}  // namespace

int main() {
  int major = 0, minor = 0, micro = 0;
  fluid_version(&major, &minor, &micro);
  CHECK(major == 1 && minor == 2 && micro == 2);
  CHECK(std::strcmp(fluid_version_str(), "1.2.2") == 0);

  fluid_settings_t* settings = new_fluid_settings();
  CHECK(settings != NULL);
  CHECK(fluid_settings_setnum(settings, "synth.sample-rate", 44100.0) == 1);
  // Without effects, silence in gives exact zeros out.
  CHECK(fluid_settings_setstr(settings, "synth.reverb.active", "no") == 1);
  CHECK(fluid_settings_setstr(settings, "synth.chorus.active", "no") == 1);
  fluid_synth_t* synth = new_fluid_synth(settings);
  CHECK(synth != NULL);
  CHECK(fluid_synth_get_polyphony(synth) == 256);
  CHECK(fluid_synth_count_midi_channels(synth) == 16);

  std::vector<float> left, right;
  CHECK(render(synth, left, right) == 0);
  for (int i = 0; i < kFrames; ++i) {
    CHECK(left[i] == 0.0f && right[i] == 0.0f);
  }

  // 0.1 s of a 441 Hz square wave at the 44.1 kHz a RAM sample plays at.
  std::vector<short> wave(kWaveFrames);
  for (int i = 0; i < kWaveFrames; ++i) {
    wave[i] = static_cast<short>(i % 100 < 50 ? 16000 : -16000);
  }
  fluid_sample_t* sample = new_fluid_ramsample();
  CHECK(sample != NULL);
  CHECK(fluid_sample_set_sound_data(sample, &wave[0], kWaveFrames, 1, 60) ==
        0);
  fluid_sfont_t* sfont = fluid_ramsfont_create_sfont();
  CHECK(sfont != NULL);
  CHECK(fluid_ramsfont_add_izone(static_cast<fluid_ramsfont_t*>(sfont->data),
                                 0, 0, sample, 0, 127) == 0);
  CHECK(fluid_synth_add_sfont(synth, sfont) == 1);
  CHECK(fluid_synth_sfcount(synth) == 1);
  CHECK(fluid_synth_program_select(synth, 0, 1, 0, 0) == 0);

  CHECK(fluid_synth_get_active_voice_count(synth) == 0);
  CHECK(fluid_synth_noteon(synth, 0, 60, 100) == 0);
  CHECK(fluid_synth_get_active_voice_count(synth) == 1);
  CHECK(render(synth, left, right) == 0);
  bool nonzero = false;
  for (int i = 0; i < kFrames; ++i) {
    CHECK(left[i] >= -1.0f && left[i] <= 1.0f);
    CHECK(right[i] >= -1.0f && right[i] <= 1.0f);
    nonzero = nonzero || left[i] != 0.0f;
  }
  CHECK(nonzero);

  // The shortest release, 16 ms, ends within 1024 frames: long before the
  // sample's remaining 3898 would.
  CHECK(fluid_synth_noteoff(synth, 0, 60) == 0);
  CHECK(render(synth, left, right) == 0);
  CHECK(render(synth, left, right) == 0);
  CHECK(fluid_synth_get_active_voice_count(synth) == 0);
  // No voice is left on for a second note-off to release.
  CHECK(fluid_synth_noteoff(synth, 0, 60) == -1);

  // Deleting the synth deletes the soundfont and its sample.
  CHECK(delete_fluid_synth(synth) == 0);
  delete_fluid_settings(settings);
  return 0;
}
