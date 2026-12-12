#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include <stk/ADSR.h>
#include <stk/BiQuad.h>
#include <stk/Delay.h>
#include <stk/Envelope.h>
#include <stk/FileRead.h>
#include <stk/FileWvIn.h>
#include <stk/FileWvOut.h>
#include <stk/Fir.h>
#include <stk/Iir.h>
#include <stk/MidiFileIn.h>
#include <stk/OnePole.h>
#include <stk/SKINImsg.h>
#include <stk/SineWave.h>
#include <stk/Skini.h>
#include <Stk.h>

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::cerr << "FAIL: " << what << '\n';
    ++failures;
  }
}

bool near(double a, double b, double eps = 1e-9) {
  return std::fabs(a - b) <= eps;
}

void test_filters() {
  // A delay line of 3 samples returns an impulse on the fourth tick.
  stk::Delay delay(3, 8);
  const double in[5] = {1, 0, 0, 0, 0};
  const double want[5] = {0, 0, 0, 1, 0};
  for (int i = 0; i < 5; ++i) {
    check(near(delay.tick(in[i]), want[i]), "Delay impulse response");
  }

  std::vector<stk::StkFloat> b = {0.5, 0.25};
  stk::Fir fir(b);
  check(near(fir.tick(1), 0.5), "Fir tap 0");
  check(near(fir.tick(0), 0.25), "Fir tap 1");
  check(near(fir.tick(0), 0.0), "Fir tail");

  std::vector<stk::StkFloat> ib = {1.0};
  std::vector<stk::StkFloat> ia = {1.0, -0.5};
  stk::Iir iir(ib, ia);
  check(near(iir.tick(1), 1.0), "Iir y0");
  check(near(iir.tick(0), 0.5), "Iir y1");
  check(near(iir.tick(0), 0.25), "Iir y2");

  // setPole(0.5) is unity gain at DC: b0 = 1 - 0.5, a1 = -0.5.
  stk::OnePole pole;
  pole.setPole(0.5);
  check(near(pole.tick(1), 0.5), "OnePole y0");
  check(near(pole.tick(1), 0.75), "OnePole y1");
  check(near(pole.tick(1), 0.875), "OnePole y2");

  // A BiQuad with b0 = 1 and every other coefficient zero passes input through.
  stk::BiQuad biquad;
  biquad.setCoefficients(1, 0, 0, 0, 0);
  check(near(biquad.tick(0.75), 0.75), "BiQuad pass-through");
  check(near(biquad.tick(-0.5), -0.5), "BiQuad pass-through 2");
}

void test_generators() {
  stk::Stk::setSampleRate(44100.0);
  stk::SineWave sine;
  sine.setFrequency(44100.0 / 4.0);
  const double want[5] = {0, 1, 0, -1, 0};
  for (int i = 0; i < 5; ++i) {
    check(near(sine.tick(), want[i], 1e-6), "SineWave quarter-rate cycle");
  }

  stk::Envelope env;
  env.setRate(0.25);
  env.keyOn();
  const double up[5] = {0.25, 0.5, 0.75, 1.0, 1.0};
  for (int i = 0; i < 5; ++i) {
    check(near(env.tick(), up[i]), "Envelope ramp");
  }

  // Attack 4 samples, no decay, full sustain.
  stk::ADSR adsr;
  adsr.setAllTimes(4.0 / 44100.0, 0.001, 1.0, 0.001);
  adsr.keyOn();
  double last = 0;
  bool rising = true;
  for (int i = 0; i < 3; ++i) {
    const double v = adsr.tick();
    rising = rising && v > last;
    last = v;
  }
  check(rising && last < 1.0, "ADSR attack rises");
  check(near(adsr.tick(), 1.0, 1e-9), "ADSR reaches full level");
}

const char* const kWav = "stk-consumer-test.wav";
const char* const kMid = "stk-consumer-test.mid";
const char* const kSkini = "stk-consumer-test.ski";

void test_audio_file() {
  // FileRead sizes a WAV as bytes / bitsPerSample / channels * 8 frames, so use
  // a multiple of 8 frames.
  const unsigned frames = 64;
  {
    stk::FileWvOut out(kWav, 1, stk::FileWrite::FILE_WAV, stk::Stk::STK_FLOAT32);
    for (unsigned i = 0; i < frames; ++i) out.tick((static_cast<int>(i) - 32) / 64.0);
  }
  {
    stk::FileRead reader(kWav);
    check(reader.fileSize() == frames, "FileRead frame count");
    check(reader.channels() == 1, "FileRead channel count");
  }
  stk::FileWvIn in(kWav, false, false);
  check(in.getSize() == frames, "FileWvIn size");
  for (unsigned i = 0; i < frames; ++i) {
    check(near(in.tick(), (static_cast<int>(i) - 32) / 64.0), "FileWav round trip");
  }
  in.closeFile();
  std::remove(kWav);

  bool threw = false;
  stk::Stk::printErrors(false);
  try {
    stk::FileRead missing("stk-consumer-test-missing.wav");
  } catch (const stk::StkError&) {
    threw = true;
  }
  check(threw, "FileRead of a missing file throws StkError");
}

void test_midi_file() {
  // Format 0, one track, 96 ticks per quarter; note-on 60 at delta 0, note-off after 96 ticks.
  const unsigned char file[] = {
      'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96,
      'M', 'T', 'r', 'k', 0, 0, 0, 12,
      0x00, 0x90, 60, 100,
      0x60, 0x80, 60, 0,
      0x00, 0xFF, 0x2F, 0x00};
  {
    std::ofstream f(kMid, std::ios::binary);
    f.write(reinterpret_cast<const char*>(file), sizeof file);
  }
  {
    stk::MidiFileIn midi(kMid);
    check(midi.getFileFormat() == 0, "MidiFileIn format");
    check(midi.getNumberOfTracks() == 1, "MidiFileIn track count");
    check(midi.getDivision() == 96, "MidiFileIn division");

    std::vector<unsigned char> ev;
    midi.getNextMidiEvent(&ev, 0);
    check(ev.size() == 3 && ev[0] == 0x90 && ev[1] == 60 && ev[2] == 100, "MidiFileIn note-on");
    unsigned long delta = midi.getNextMidiEvent(&ev, 0);
    check(delta == 96, "MidiFileIn note-off delta");
    check(ev.size() == 3 && ev[0] == 0x80 && ev[1] == 60, "MidiFileIn note-off");
    // 96 ticks per quarter note at the default 120 bpm is 0.5 s per quarter.
    check(near(midi.getTickSeconds(0), 0.5 / 96.0, 1e-9), "MidiFileIn tick duration");
  }
  std::remove(kMid);
}

void test_skini() {
  {
    std::ofstream f(kSkini);
    f << "NoteOn 0.5 2 60 100\n";
  }
  {
    stk::Skini skini;
    check(skini.setFile(kSkini), "Skini::setFile");
    stk::Skini::Message m;
    check(skini.nextMessage(m) == __SK_NoteOn_, "Skini NoteOn type");
    check(m.channel == 2, "Skini channel");
    check(near(m.time, 0.5), "Skini time");
    check(m.intValues[0] == 60 && m.intValues[1] == 100, "Skini values");
  }
  std::remove(kSkini);
}

}  // namespace

int main() {
  test_filters();
  test_generators();
  test_audio_file();
  test_midi_file();
  test_skini();
  if (failures != 0) {
    std::cerr << failures << " check(s) failed\n";
    return 1;
  }
  std::cout << "ok\n";
  return 0;
}
