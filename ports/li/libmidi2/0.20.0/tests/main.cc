#include <libmidi2/bytestreamToUMP.h>
#include <libmidi2/mcoded7.h>
#include <libmidi2/midiCIMessageCreate.h>
#include <libmidi2/midiCIProcessor.h>
#include <libmidi2/umpMessageCreate.h>
#include <libmidi2/umpProcessor.h>
#include <libmidi2/umpToMIDI2Protocol.h>
#include <libmidi2/utils.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>

static int failures = 0;

#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) {                                                        \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
      ++failures;                                                         \
    }                                                                     \
  } while (0)

int main() {
  // UMP creation and the min-center-max scaling.
  CHECK(UMPMessage::mt2NoteOn(0, 1, 60, 100) == 0x20913C64u);
  CHECK(UMPMessage::mt2CC(2, 3, 7, 127) == 0x22B3077Fu);
  CHECK(M2Utils::scaleUp(64, 7, 16) == 32768u);
  CHECK(M2Utils::scaleUp(100, 7, 16) == 51492u);
  CHECK(M2Utils::scaleUp(127, 7, 16) == 65535u);

  // Receiving: MIDI 1.0 channel voice messages in UMP, scaled to MIDI 2.0.
  umpProcessor proc;
  proc.refpoint = nullptr;
  umpCVM got;
  int count = 0;
  proc.setCVM([&](umpCVM m) {
    got = m;
    ++count;
  });
  proc.processUMP(0x20913C64u);
  CHECK(count == 1);
  CHECK(got.messageType == UMP_M1CVM);
  CHECK(got.umpGroup == 0);
  CHECK(got.status == NOTE_ON);
  CHECK(got.channel == 1);
  CHECK(got.note == 60);
  CHECK(got.value == 51492u);
  proc.processUMP(UMPMessage::mt2CC(2, 3, 7, 127));
  CHECK(count == 2);
  CHECK(got.umpGroup == 2);
  CHECK(got.status == CC);
  CHECK(got.channel == 3);
  CHECK(got.index == 7);
  CHECK(got.value == 0xFFFFFFFFu);

  // Bytestream to UMP.
  bytestreamToUMP bs;
  bs.bytestreamParse(0x91);
  bs.bytestreamParse(0x3C);
  bs.bytestreamParse(0x64);
  CHECK(bs.availableUMP());
  CHECK(bs.readUMP() == 0x20913C64u);
  CHECK(!bs.availableUMP());

  // MIDI 1.0 CC 7 in UMP to the MIDI 2.0 protocol.
  umpToMIDI2Protocol up;
  up.UMPStreamParse(0x20B1077Fu);
  CHECK(up.availableUMP());
  CHECK(up.readUMP() == 0x40B10700u);
  CHECK(up.readUMP() == 0xFFFFFFFFu);

  // Mcoded7 encoding and decoding of seven bytes.
  const uint8_t raw[7] = {0x80, 0x01, 0xFF, 0x7F, 0x00, 0x81, 0xC0};
  const uint8_t enc[8] = {0x53, 0x00, 0x01, 0x7F, 0x7F, 0x00, 0x01, 0x40};
  mcoded7Encode e;
  e.reset();
  for (uint8_t b : raw) e.parseByte(b);
  CHECK(std::memcmp(e.dump, enc, 8) == 0);
  mcoded7Decode d;
  d.reset();
  for (uint8_t b : enc) d.parseS7Byte(b);
  CHECK(std::memcmp(d.dump, raw, 7) == 0);

  // MIDI-CI discovery request: exact bytes, then parsed back.
  uint8_t sysex[64];
  const std::array<uint8_t, 3> manu = {{0x00, 0x01, 0x02}};
  const std::array<uint8_t, 2> fam = {{0x03, 0x04}};
  const std::array<uint8_t, 2> model = {{0x05, 0x06}};
  const std::array<uint8_t, 4> ver = {{0x07, 0x08, 0x09, 0x0A}};
  uint16_t len = CIMessage::sendDiscoveryRequest(sysex, 1, 0x1234567, manu, fam,
                                                 model, ver, 0x0F, 0x200, 0);
  const uint8_t want[] = {0x7E, 0x7F, 0x0D, 0x70, 0x01, 0x67, 0x0A, 0x0D, 0x09,
                          0x7F, 0x7F, 0x7F, 0x7F, 0x00, 0x01, 0x02, 0x03, 0x04,
                          0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0F, 0x00, 0x04,
                          0x00, 0x00};
  CHECK(len == sizeof want);
  CHECK(len == sizeof want && std::memcmp(sysex, want, len) == 0);

  midiCIProcessor ci;
  ci.refpoint = nullptr;
  bool seen = false;
  ci.setRecvDiscovery([&](MIDICI d, std::array<uint8_t, 3> m,
                          std::array<uint8_t, 2> f, std::array<uint8_t, 2> mo,
                          std::array<uint8_t, 4> v, uint8_t support,
                          uint16_t maxSysex, uint8_t) {
    seen = d.remoteMUID == 0x1234567 && m == manu && f == fam && mo == model &&
           v == ver && support == 0x0F && maxSysex == 0x200;
  });
  ci.startSysex7(0, 0x7F);
  for (uint16_t i = 0; i < len; ++i) ci.processMIDICI(sysex[i]);
  ci.endSysex7();
  CHECK(seen);

  if (failures == 0) std::puts("ok");
  return failures != 0;
}
