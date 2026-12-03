#include <mt32emu.h>

#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>

namespace {

// Logs everything the parser reports, in order.
class Recorder : public MT32Emu::MidiStreamParser {
 public:
  std::string log;

 protected:
  void handleShortMessage(const MT32Emu::Bit32u message) {
    std::ostringstream s;
    s << "short:" << std::hex << message << ";";
    log += s.str();
  }
  void handleSysex(const MT32Emu::Bit8u stream[], const MT32Emu::Bit32u length) {
    std::ostringstream s;
    s << "sysex:" << length << ":" << std::hex << int(stream[0]) << ","
      << int(stream[length - 1]) << ";";
    log += s.str();
  }
  void handleSystemRealtimeMessage(const MT32Emu::Bit8u realtime) {
    std::ostringstream s;
    s << "rt:" << std::hex << int(realtime) << ";";
    log += s.str();
  }
  void printDebug(const char *message) { log += std::string("debug:") + message + ";"; }
};

int failures = 0;

void check(bool ok, int line, const char *what) {
  if (!ok) {
    std::printf("FAIL line %d: %s\n", line, what);
    ++failures;
  }
}
#define CHECK(cond) check((cond), __LINE__, #cond)

void expect_log(const std::string &got, const std::string &want, int line) {
  if (got != want) {
    std::printf("FAIL line %d\n got:  %s\n want: %s\n", line, got.c_str(), want.c_str());
    ++failures;
  }
}

}  // namespace

int main() {
  CHECK(std::strcmp(MT32Emu::Synth::getLibraryVersionString(), "2.8.6") == 0);
  CHECK(MT32Emu::Synth::getLibraryVersionInt() == 0x020806u);
  CHECK(MT32Emu::Synth::calcSysexChecksum(
            reinterpret_cast<const MT32Emu::Bit8u *>("\x10\x00\x16\x01"), 4) == 0x59);

  {
    // Note on, running status, realtime in between, a sysex, program change.
    static const MT32Emu::Bit8u stream[] = {0x90, 0x40, 0x7f, 0x41, 0x00, 0xf8,
                                            0xf0, 0x41, 0x10, 0x16, 0x12, 0xf7,
                                            0xc0, 0x05};
    Recorder r;
    r.parseStream(stream, sizeof stream);
    expect_log(r.log, "short:7f4090;short:4190;rt:f8;sysex:6:f0,f7;short:5c0;", __LINE__);
  }
  {
    // Each data byte without a status byte before it is reported.
    static const MT32Emu::Bit8u stream[] = {0x40, 0x7f};
    Recorder r;
    r.parseStream(stream, sizeof stream);
    expect_log(r.log,
               "debug:processStatusByte: No valid running status yet, MIDI message ignored;"
               "debug:processStatusByte: No valid running status yet, MIDI message ignored;",
               __LINE__);
  }
  {
    // A note on cut short by the next status byte.
    static const MT32Emu::Bit8u stream[] = {0x90, 0x40, 0x80, 0x40, 0x00};
    Recorder r;
    r.parseStream(stream, sizeof stream);
    expect_log(r.log,
               "debug:parseShortMessageDataBytes: Invalid short message: status 90, "
               "expected length 3, actual 2 -> ignored;short:4080;",
               __LINE__);
  }
  {
    // A sysex that never ends is dropped when the next status byte arrives.
    static const MT32Emu::Bit8u stream[] = {0xf0, 0x41, 0x10, 0x90, 0x40, 0x7f};
    Recorder r;
    r.parseStream(stream, sizeof stream);
    expect_log(r.log,
               "debug:parseSysex: SysEx message lacks end-of-sysex (0xf7), ignored;short:7f4090;",
               __LINE__);
  }

  {
    // Without ROM images nothing can be identified.
    MT32Emu::Bit8u blank[1024] = {0};
    MT32Emu::ArrayFile file(blank, sizeof blank);
    CHECK(MT32Emu::ROMInfo::getROMInfo(&file) == NULL);
    const MT32Emu::ROMImage *image = MT32Emu::ROMImage::makeROMImage(&file);
    CHECK(image != NULL && image->getROMInfo() == NULL);
    MT32Emu::ROMImage::freeROMImage(image);
    MT32Emu::Synth synth;
    CHECK(!synth.isOpen());

    // SHA-1 of "abc" (FIPS 180 test vector), as ROM identification computes it.
    MT32Emu::ArrayFile abc(reinterpret_cast<const MT32Emu::Bit8u *>("abc"), 3);
    CHECK(std::strcmp(abc.getSHA1(), "a9993e364706816aba3e25717850c26c9cd0d89d") == 0);
  }

  if (failures == 0) {
    std::puts("libmt32emu C++ OK");
  }
  return failures != 0;
}
