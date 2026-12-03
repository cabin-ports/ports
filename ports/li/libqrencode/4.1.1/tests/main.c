/* Consumer test: version API, QR and Micro QR encoding at fixed versions
   and levels (size and FNV-1a of the module bitmap), numeric/alphanumeric/
   8-bit/Kanji input, binary data, structured append and error reporting. */
#include <qrencode.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(int ok, const char *what, int line)
{
  if (!ok) {
    fprintf(stderr, "main.c:%d: check failed: %s\n", line, what);
    ++failures;
  }
}
#define CHECK(cond) check((cond) ? 1 : 0, #cond, __LINE__)

static unsigned long hash(const QRcode *q)
{
  unsigned long h = 2166136261UL;
  int i, n = q->width * q->width;
  for (i = 0; i < n; ++i) {
    h ^= (unsigned long)(q->data[i] & 1);
    h = (h * 16777619UL) & 0xffffffffUL;
  }
  return h;
}

/* Checks version, width and module hash, then frees the symbol. */
static void check_symbol(QRcode *q, int version, int width, unsigned long h,
                         int line)
{
  check(q != NULL, "symbol encoded", line);
  if (q == NULL) return;
  check(q->version == version, "version", line);
  check(q->width == width, "width", line);
  check(hash(q) == h, "module hash", line);
  QRcode_free(q);
}
#define SYMBOL(q, v, w, h) check_symbol((q), (v), (w), (h), __LINE__)

static void test_version(void)
{
  int major = 0, minor = 0, micro = 0;
  QRcode_APIVersion(&major, &minor, &micro);
  CHECK(major == 4 && minor == 1 && micro == 1);
  CHECK(strcmp(QRcode_APIVersionString(), "4.1.1") == 0);
}

static void test_qr(void)
{
  QRcode *q;
  QRinput *input;
  QRcode *via_input;

  /* Version 2 at level H; the finder corners are dark and the separator
     after the first finder row is light. */
  q = QRcode_encodeString("abcdefghijk123456789012", 0, QR_ECLEVEL_H,
                          QR_MODE_8, 0);
  CHECK(q != NULL);
  if (q != NULL) {
    CHECK((q->data[0] & 1) && (q->data[24] & 1) && (q->data[24 * 25] & 1));
    CHECK(!(q->data[7] & 1));
    SYMBOL(q, 2, 25, 827101827UL);
  }

  /* The string API and an explicit numeric QRinput agree module for module. */
  q = QRcode_encodeString("0123456", 0, QR_ECLEVEL_L, QR_MODE_8, 0);
  input = QRinput_new2(0, QR_ECLEVEL_L);
  CHECK(input != NULL);
  via_input = NULL;
  if (input != NULL) {
    CHECK(QRinput_append(input, QR_MODE_NUM, 7,
                         (const unsigned char *)"0123456") == 0);
    via_input = QRcode_encodeInput(input);
    QRinput_free(input);
  }
  CHECK(q != NULL && via_input != NULL);
  if (q != NULL && via_input != NULL)
    CHECK(q->width == via_input->width &&
          memcmp(q->data, via_input->data, (size_t)q->width * q->width) == 0);
  QRcode_free(via_input);
  if (q != NULL) SYMBOL(q, 1, 21, 928289613UL);

  /* A requested version is honoured; without one the smallest fits. */
  SYMBOL(QRcode_encodeString("HELLO WORLD", 5, QR_ECLEVEL_M, QR_MODE_8, 1), 5,
         37, 3700782567UL);
  SYMBOL(QRcode_encodeString("HELLO WORLD", 0, QR_ECLEVEL_Q, QR_MODE_8, 1), 1,
         21, 4025879585UL);
  SYMBOL(QRcode_encodeString8bit(
             "The quick brown fox jumps over the lazy dog", 0, QR_ECLEVEL_Q),
         4, 33, 1313118896UL);
}

static void test_data_and_kanji(void)
{
  static const unsigned char binary[] = {0, 1, 2, 0, 255};
  /* "nihongo" in Shift_JIS: three double-byte characters. */
  static const char sjis[] = "\x93\xfa\x96\x7b\x8c\xea";

  SYMBOL(QRcode_encodeData(5, binary, 0, QR_ECLEVEL_L), 1, 21, 39858179UL);
  SYMBOL(QRcode_encodeString(sjis, 0, QR_ECLEVEL_M, QR_MODE_KANJI, 1), 1, 21,
         2188910533UL);
  /* The same bytes in 8-bit mode give a different symbol. */
  SYMBOL(QRcode_encodeString8bit(sjis, 0, QR_ECLEVEL_M), 1, 21, 665631745UL);
}

static void test_micro_and_structured(void)
{
  QRcode_List *list;

  SYMBOL(QRcode_encodeStringMQR("01234567", 1, QR_ECLEVEL_L, QR_MODE_8, 1), 2,
         13, 3109979406UL);
  SYMBOL(QRcode_encodeStringMQR("hello", 3, QR_ECLEVEL_M, QR_MODE_8, 1), 3, 15,
         426255715UL);

  list = QRcode_encodeStringStructured(
      "01234567890123456789012345678901234567890123456789012345678901234567890"
      "12345678901234567890123456789012345678901234567890123456789",
      1, QR_ECLEVEL_L, QR_MODE_8, 1);
  CHECK(list != NULL);
  if (list != NULL) {
    CHECK(QRcode_List_size(list) == 4);
    QRcode_List_free(list);
  }
}

static void test_errors(void)
{
  errno = 0;
  CHECK(QRcode_encodeString("a", 0, (QRecLevel)4, QR_MODE_8, 1) == NULL);
  CHECK(errno == EINVAL);
  errno = 0;
  CHECK(QRcode_encodeString(NULL, 0, QR_ECLEVEL_L, QR_MODE_8, 1) == NULL);
  CHECK(errno == EINVAL);
  errno = 0;
  CHECK(QRcode_encodeString("", 0, QR_ECLEVEL_L, QR_MODE_8, 1) == NULL);
  CHECK(errno == EINVAL);
  errno = 0;
  CHECK(QRcode_encodeString("a", 41, QR_ECLEVEL_L, QR_MODE_8, 1) == NULL);
  CHECK(errno == EINVAL);
}

int main(void)
{
  test_version();
  test_qr();
  test_data_and_kanji();
  test_micro_and_structured();
  test_errors();
  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  return 0;
}
