#include <cmath>
#include <cstdio>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <flashlight/lib/text/String.h>
#include <flashlight/lib/text/decoder/LexiconFreeDecoder.h>
#include <flashlight/lib/text/decoder/Trie.h>
#include <flashlight/lib/text/decoder/lm/ZeroLM.h>
#include <flashlight/lib/text/dictionary/Dictionary.h>

using namespace fl::lib;
using namespace fl::lib::text;

static int failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      std::printf("FAIL line %d: %s\n", __LINE__, #cond);              \
      ++failures;                                                      \
    }                                                                  \
  } while (0)

int main() {
  // Dictionary built from a list of entries.
  Dictionary dict(std::vector<std::string>{"a", "b", "c"});
  CHECK(dict.entrySize() == 3 && dict.indexSize() == 3);
  CHECK(dict.getIndex("b") == 1 && dict.getEntry(2) == "c");
  CHECK(dict.contains("a") && !dict.contains("z"));
  CHECK((dict.mapIndicesToEntries({2, 0}) == std::vector<std::string>{"c", "a"}));
  CHECK((dict.mapEntriesToIndices({"c", "b"}) == std::vector<int>{2, 1}));
  bool threw = false;
  try {
    dict.getIndex("z");
  } catch (const std::invalid_argument&) {
    threw = true;
  }
  CHECK(threw);
  dict.setDefaultIndex(0);
  CHECK(dict.getIndex("z") == 0);
  dict.addEntry("alias", 1);
  CHECK(dict.entrySize() == 4 && dict.indexSize() == 3 && dict.getEntry(1) == "b");

  // A stream dictionary maps every token of a line to the same index.
  std::istringstream lines("a\nb c\n");
  Dictionary fromStream(lines);
  CHECK(fromStream.entrySize() == 3 && fromStream.indexSize() == 2);
  CHECK(fromStream.getIndex("c") == 1 && fromStream.getEntry(1) == "b");

  // String helpers.
  CHECK(trim("  \t hi there \n") == "hi there");
  CHECK((splitOnWhitespace("a  b\tc", true) == std::vector<std::string>{"a", "b", "c"}));
  CHECK((split(',', "x,,y") == std::vector<std::string>{"x", "", "y"}));
  CHECK(join("-", std::vector<std::string>{"a", "b", "c"}) == "a-b-c");
  CHECK(format("%d:%s", 42, "ok") == "42:ok");
  CHECK(startsWith("flashlight", "flash") && endsWith("flashlight", "light"));

  // Trie: two words sharing a prefix.
  Trie trie(4, 0);
  trie.insert({1, 2}, 7, 0.5f);
  trie.insert({1, 3}, 8, 1.5f);
  auto hit = trie.search({1, 3});
  CHECK(hit && hit->labels.size() == 1 && hit->labels[0] == 8 && hit->scores[0] == 1.5f);
  CHECK(trie.search({1}) && trie.search({1})->labels.empty());
  CHECK(!trie.search({2}));

  // CTC decoding without a language model: tokens 0 = sil, 1 = "a", 2 = blank.
  const float emissions[] = {
      0.f, 5.f, 0.f,
      0.f, 5.f, 0.f,
      0.f, 0.f, 5.f,
      0.f, 5.f, 0.f,
  };
  LexiconFreeDecoderOptions opt{10, 3, 100.0, 0.0, 0.0, false, CriterionType::CTC};
  LexiconFreeDecoder decoder(opt, std::make_shared<ZeroLM>(), 0, 2, {});
  decoder.decodeBegin();
  decoder.decodeStep(emissions, 4, 3);
  decoder.decodeEnd();
  DecodeResult best = decoder.getBestHypothesis();
  CHECK(std::fabs(best.score - 20.0) < 1e-6);
  // The path is the leading and trailing sil around a, a, blank, a.
  CHECK((best.tokens == std::vector<int>{0, 1, 1, 2, 1, 0}));
  CHECK(decoder.nHypothesis() > 0);

  if (failures) return 1;
  std::puts("ok");
  return 0;
}
