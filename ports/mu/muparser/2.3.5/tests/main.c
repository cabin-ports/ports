#include <muParserDLL.h>
#include <stdio.h>

static int failures = 0;

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond);                  \
      ++failures;                                                              \
    }                                                                          \
  } while (0)

int main(void) {
  muParserHandle_t h = mupCreate(muBASETYPE_FLOAT);
  muFloat_t a = 2.0;
  mupDefineVar(h, "a", &a);
  mupSetExpr(h, "a*2+sin(0)");
  CHECK(mupEval(h) == 4.0);
  CHECK(mupError(h) == 0);

  mupSetExpr(h, "1+");
  mupEval(h);
  CHECK(mupError(h) != 0);
  CHECK(mupGetErrorCode(h) == 2); /* ecUNEXPECTED_EOF */
  mupRelease(h);

  h = mupCreate(muBASETYPE_INT);
  mupSetExpr(h, "0x10+1");
  CHECK(mupEval(h) == 17.0);
  mupRelease(h);

  return failures == 0 ? 0 : 1;
}
