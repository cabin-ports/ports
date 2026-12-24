#include <SheenBidi/SheenBidi.h>

#include <iostream>
#include <string>

// "price: " and an Arabic word in UTF-16, then a second paragraph.
static const SBUInt16 text[] = {'p', 'r',    'i',    'c',    'e',  ':',
                                ' ', 0x0633, 0x0639, 0x0631, '\n', 'x'};

int main() {
  const SBUInteger length = sizeof(text) / sizeof(text[0]);
  SBCodepointSequence sequence = {SBStringEncodingUTF16, text, length};
  SBAlgorithmRef algorithm = SBAlgorithmCreate(&sequence);
  SBUInteger first = 0;
  SBUInteger separator = 0;
  SBAlgorithmGetParagraphBoundary(algorithm, 0, length, &first, &separator);
  SBParagraphRef paragraph =
      SBAlgorithmCreateParagraph(algorithm, 0, first, SBLevelDefaultRTL);

  std::string levels;
  const SBLevel *level = SBParagraphGetLevelsPtr(paragraph);
  for (SBUInteger i = 0; i < SBParagraphGetLength(paragraph); ++i)
    levels += static_cast<char>('0' + level[i]);
  SBParagraphRelease(paragraph);
  SBAlgorithmRelease(algorithm);

  if (first != 11 || separator != 1 || levels != "00000001110" ||
      SBCodepointGetBidiType(0x0633) != SBBidiTypeAL) {
    std::cerr << first << ' ' << separator << ' ' << levels << '\n';
    return 1;
  }
  return 0;
}
