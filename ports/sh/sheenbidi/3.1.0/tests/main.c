#include <SheenBidi/SheenBidi.h>

#include <stdio.h>
#include <string.h>

static int failures = 0;

#define EXPECT(condition)                                                      \
  do {                                                                         \
    if (!(condition)) {                                                        \
      fprintf(stderr, "line %d: %s\n", __LINE__, #condition);                  \
      ++failures;                                                              \
    }                                                                          \
  } while (0)

/* Alef, bet, " (car) ", gimel: the paragraph runs from right to left, "car"
   from left to right, and the brackets belong to the Hebrew text. */
static const char text[] = "\xd7\x90\xd7\x91 (car) \xd7\x92";

static void runs(SBLineRef line) {
  static const SBRun expected[] = {{9, 4, 1}, {6, 3, 2}, {0, 6, 1}};
  const SBRun *run = SBLineGetRunsPtr(line);
  SBUInteger i;
  EXPECT(SBLineGetRunCount(line) == 3);
  for (i = 0; i < 3 && i < SBLineGetRunCount(line); ++i) {
    EXPECT(run[i].offset == expected[i].offset);
    EXPECT(run[i].length == expected[i].length);
    EXPECT(run[i].level == expected[i].level);
  }
}

static void mirrors(SBLineRef line) {
  SBMirrorLocatorRef locator = SBMirrorLocatorCreate();
  const SBMirrorAgent *agent = SBMirrorLocatorGetAgent(locator);
  int count = 0;
  SBMirrorLocatorLoadLine(locator, line, text);
  while (SBMirrorLocatorMoveNext(locator)) {
    EXPECT(agent->index == 5 || agent->index == 9);
    EXPECT(agent->codepoint == (agent->index == 5 ? '(' : ')'));
    EXPECT(agent->mirror == (agent->index == 5 ? ')' : '('));
    ++count;
  }
  EXPECT(count == 2);
  SBMirrorLocatorRelease(locator);
}

/* The brackets take the script of the text around them. */
static void scripts(const SBCodepointSequence *sequence) {
  static const SBScriptAgent expected[] = {
      {0, 6, SBScriptHEBR}, {6, 3, SBScriptLATN}, {9, 4, SBScriptHEBR}};
  SBScriptLocatorRef locator = SBScriptLocatorCreate();
  const SBScriptAgent *agent = SBScriptLocatorGetAgent(locator);
  int count = 0;
  SBScriptLocatorLoadCodepoints(locator, sequence);
  while (SBScriptLocatorMoveNext(locator)) {
    if (count < 3) {
      EXPECT(agent->offset == expected[count].offset);
      EXPECT(agent->length == expected[count].length);
      EXPECT(agent->script == expected[count].script);
    }
    ++count;
  }
  EXPECT(count == 3);
  SBScriptLocatorRelease(locator);
}

int main(void) {
  SBCodepointSequence sequence;
  SBAlgorithmRef algorithm;
  SBParagraphRef paragraph;
  SBLineRef line;

  EXPECT(strcmp(SBVersionGetString(), "3.1.0") == 0);
  sequence.stringEncoding = SBStringEncodingUTF8;
  sequence.stringBuffer = text;
  sequence.stringLength = sizeof(text) - 1;
  algorithm = SBAlgorithmCreate(&sequence);
  paragraph = SBAlgorithmCreateParagraph(algorithm, 0, sizeof(text) - 1,
                                         SBLevelDefaultLTR);
  EXPECT(SBParagraphGetBaseLevel(paragraph) == 1);
  EXPECT(SBParagraphGetLength(paragraph) == sizeof(text) - 1);
  line = SBParagraphCreateLine(paragraph, 0, sizeof(text) - 1);

  runs(line);
  mirrors(line);
  scripts(&sequence);

  SBLineRelease(line);
  SBParagraphRelease(paragraph);
  SBAlgorithmRelease(algorithm);
  return failures != 0;
}
