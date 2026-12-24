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
#include <stk/Messager.h>
#include <stk/MidiFileIn.h>
#include <stk/OnePole.h>
#include <stk/SKINImsg.h>
#include <stk/SineWave.h>
#include <stk/Skini.h>
#include <Stk.h>

#if defined(__STK_REALTIME__)
#include <stk/InetWvIn.h>
#include <stk/InetWvOut.h>
#include <stk/Mutex.h>
#include <stk/RtAudio.h>
#include <stk/RtMidi.h>
#include <stk/RtWvIn.h>
#include <stk/RtWvOut.h>
#include <stk/Thread.h>
#elif defined(__APPLE__) || defined(_WIN32)
#error "the realtime build is the default on macOS and Windows"
#endif

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::cerr << "FAIL: " << what << '\n';
    ++failures;
  }
}

bool close_to(double a, double b, double eps = 1e-9) {
  return std::fabs(a - b) <= eps;
}

void test_filters() {
  // A delay line of 3 samples returns an impulse on the fourth tick.
  stk::Delay delay(3, 8);
  const double in[5] = {1, 0, 0, 0, 0};
  const double want[5] = {0, 0, 0, 1, 0};
  for (int i = 0; i < 5; ++i) {
    check(close_to(delay.tick(in[i]), want[i]), "Delay impulse response");
  }

  std::vector<stk::StkFloat> b = {0.5, 0.25};
  stk::Fir fir(b);
  check(close_to(fir.tick(1), 0.5), "Fir tap 0");
  check(close_to(fir.tick(0), 0.25), "Fir tap 1");
  check(close_to(fir.tick(0), 0.0), "Fir tail");

  std::vector<stk::StkFloat> ib = {1.0};
  std::vector<stk::StkFloat> ia = {1.0, -0.5};
  stk::Iir iir(ib, ia);
  check(close_to(iir.tick(1), 1.0), "Iir y0");
  check(close_to(iir.tick(0), 0.5), "Iir y1");
  check(close_to(iir.tick(0), 0.25), "Iir y2");

  // setPole(0.5) is unity gain at DC: b0 = 1 - 0.5, a1 = -0.5.
  stk::OnePole pole;
  pole.setPole(0.5);
  check(close_to(pole.tick(1), 0.5), "OnePole y0");
  check(close_to(pole.tick(1), 0.75), "OnePole y1");
  check(close_to(pole.tick(1), 0.875), "OnePole y2");

  // A BiQuad with b0 = 1 and every other coefficient zero passes input through.
  stk::BiQuad biquad;
  biquad.setCoefficients(1, 0, 0, 0, 0);
  check(close_to(biquad.tick(0.75), 0.75), "BiQuad pass-through");
  check(close_to(biquad.tick(-0.5), -0.5), "BiQuad pass-through 2");
}

void test_generators() {
  stk::Stk::setSampleRate(44100.0);
  stk::SineWave sine;
  sine.setFrequency(44100.0 / 4.0);
  const double want[5] = {0, 1, 0, -1, 0};
  for (int i = 0; i < 5; ++i) {
    check(close_to(sine.tick(), want[i], 1e-6), "SineWave quarter-rate cycle");
  }

  stk::Envelope env;
  env.setRate(0.25);
  env.keyOn();
  const double up[5] = {0.25, 0.5, 0.75, 1.0, 1.0};
  for (int i = 0; i < 5; ++i) {
    check(close_to(env.tick(), up[i]), "Envelope ramp");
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
  check(close_to(adsr.tick(), 1.0, 1e-9), "ADSR reaches full level");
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
    check(close_to(in.tick(), (static_cast<int>(i) - 32) / 64.0), "FileWav round trip");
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
    check(close_to(midi.getTickSeconds(0), 0.5 / 96.0, 1e-9), "MidiFileIn tick duration");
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
    check(close_to(m.time, 0.5), "Skini time");
    check(m.intValues[0] == 60 && m.intValues[1] == 100, "Skini values");
  }
  std::remove(kSkini);
}

// The realtime build guards this queue with a Mutex.
void test_messager() {
  stk::Messager messager;
  stk::Skini::Message in;
  in.type = __SK_NoteOn_;
  in.channel = 3;
  messager.pushMessage(in);
  stk::Skini::Message out;
  messager.popMessage(out);
  check(out.type == __SK_NoteOn_ && out.channel == 3, "Messager queue");
  messager.popMessage(out);
  check(out.type == 0, "Messager empty queue");
}

#if defined(__STK_REALTIME__)
struct Shared {
  stk::Mutex mutex;
  int count;
};

THREAD_RETURN THREAD_TYPE add_thousand(void* p) {
  Shared* shared = static_cast<Shared*>(p);
  for (int i = 0; i < 1000; ++i) {
    shared->mutex.lock();
    ++shared->count;
    shared->mutex.unlock();
  }
  return 0;
}

// Opens no device and no socket: a CI machine may have neither.
void test_realtime() {
  Shared shared;
  shared.count = 0;
  stk::Thread a;
  stk::Thread b;
  const bool started = a.start(&add_thousand, &shared) && b.start(&add_thousand, &shared);
  check(started, "Thread::start");
  check(a.wait() && b.wait(), "Thread::wait");
  check(shared.count == 2000, "Mutex guards a count");

#if defined(_WIN32)
  const RtAudio::Api audio = RtAudio::WINDOWS_DS;
  const RtMidi::Api midi = RtMidi::WINDOWS_MM;
#else
  const RtAudio::Api audio = RtAudio::MACOSX_CORE;
  const RtMidi::Api midi = RtMidi::MACOSX_CORE;
#endif
  std::vector<RtAudio::Api> audio_apis;
  RtAudio::getCompiledApi(audio_apis);
  check(audio_apis.size() == 1 && audio_apis[0] == audio, "RtAudio's compiled API");
  std::vector<RtMidi::Api> midi_apis;
  RtMidi::getCompiledApi(midi_apis);
  check(midi_apis.size() == 1 && midi_apis[0] == midi, "RtMidi's compiled API");

  // Without a connection, output does nothing.
  stk::InetWvOut net_out;
  net_out.tick(0.5);
  check(net_out.getFrameCount() == 0, "InetWvOut without a connection");

  // Link these only: constructing them opens an audio device or starts a
  // thread that InetWvIn never joins.
  void (stk::RtWvOut::*volatile play)() = &stk::RtWvOut::start;
  void (stk::RtWvIn::*volatile record)() = &stk::RtWvIn::start;
  bool (stk::InetWvIn::*volatile connected)() = &stk::InetWvIn::isConnected;
  check(play != 0 && record != 0 && connected != 0, "RtWvOut, RtWvIn and InetWvIn link");
}
#endif

}  // namespace

int main() {
  test_filters();
  test_generators();
  test_audio_file();
  test_midi_file();
  test_skini();
  test_messager();
#if defined(__STK_REALTIME__)
  test_realtime();
#endif
  if (failures != 0) {
    std::cerr << failures << " check(s) failed\n";
    return 1;
  }
  std::cout << "ok\n";
  return 0;
}
