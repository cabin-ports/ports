#include <liblrc/lrc_parser.h>
#include <liblrc/lyrics.h>
#include <liblrc/utils.h>

#include <cstdio>
#include <string>

static int failures = 0;

#define CHECK(cond)                                           \
  do {                                                        \
    if (!(cond)) {                                            \
      std::printf("FAIL line %d: %s\n", __LINE__, #cond);     \
      ++failures;                                             \
    }                                                         \
  } while (0)

int main() {
  lrc::LrcParser parser;
  auto lyrics = parser.ParseString(
      "[ar:Artist]\n[ti:Song]\n[00:01.00]Hello\n[00:03.50][00:10.00]World\n");
  CHECK(lyrics != nullptr);
  if (!lyrics) return 1;

  CHECK(lyrics->GetMetadata().artist == "Artist");
  CHECK(lyrics->GetMetadata().title == "Song");
  CHECK(lyrics->GetMetadata().adjustment == 0);
  // A null line is inserted before the first lyric, which starts at 1000.
  CHECK(lyrics->IteratorEnd() - lyrics->IteratorBegin() == 4);

  CHECK(lyrics->LyricAt(500).lyric.empty());
  const auto& hello = lyrics->LyricAt(2000);
  CHECK(hello.lyric == "Hello");
  CHECK(hello.start_time == 1000);
  CHECK(hello.end_time == 3500);
  const auto& world = lyrics->LyricAt(5000);
  CHECK(world.lyric == "World");
  CHECK(world.end_time == 10000);
  CHECK(lyrics->LyricAt(20000).end_time == lrc::Lyrics::kEndTimeNever);
  CHECK(lrc::Lyrics::kEndTimeNever == 1073741823);
  CHECK(lyrics->LyricAt(-1).lyric.empty());
  CHECK(lyrics->LyricAt(-1).end_time == 0);

  auto shifted = parser.ParseString("[offset:500]\n[00:01.00]Hello\n");
  CHECK(shifted != nullptr);
  if (shifted) {
    CHECK(shifted->GetMetadata().adjustment == 500);
    CHECK(shifted->LyricAt(1600).lyric == "Hello");
    CHECK(shifted->LyricAt(1600).start_time == 1500);
  }

  CHECK(lrc::utils::TimeStringToMilliseconds("01:02.50") == 62500);
  CHECK(lrc::utils::TimeStringToMilliseconds("1:61") == -1);
  CHECK(lrc::utils::MillisecondsToTimeString(62500) == "01:02.500");

  if (failures == 0) std::puts("ok");
  return failures != 0;
}
