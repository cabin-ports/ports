// C++ consumer test: the same fixed symbols as main.c through the C++
// view of qrencode.h, with the symbol freed by a guard.
#include <qrencode.h>

#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>

static int failures = 0;

static void check(bool ok, const char *what, int line)
{
  if (!ok) {
    std::fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
    ++failures;
  }
}
#define CHECK(cond) check((cond), #cond, __LINE__)

struct Symbol {
  QRcode *q;
  explicit Symbol(QRcode *code) : q(code) {}
  ~Symbol() { QRcode_free(q); }
 private:
  Symbol(const Symbol &);
  Symbol &operator=(const Symbol &);
};

static unsigned long hash(const QRcode *q)
{
  unsigned long h = 2166136261UL;
  const int n = q->width * q->width;
  for (int i = 0; i < n; ++i) {
    h ^= static_cast<unsigned long>(q->data[i] & 1);
    h = (h * 16777619UL) & 0xffffffffUL;
  }
  return h;
}

static void check_symbol(QRcode *code, int version, int width,
                         unsigned long h, int line)
{
  Symbol s(code);
  check(s.q != NULL, "symbol encoded", line);
  if (s.q == NULL) return;
  check(s.q->version == version, "version", line);
  check(s.q->width == width, "width", line);
  check(hash(s.q) == h, "module hash", line);
}
#define SYMBOL(q, v, w, h) check_symbol((q), (v), (w), (h), __LINE__)

static void test_version()
{
  int major = 0, minor = 0, micro = 0;
  QRcode_APIVersion(&major, &minor, &micro);
  CHECK(major == 4 && minor == 1 && micro == 1);
  CHECK(std::string(QRcode_APIVersionString()) == "4.1.1");
}

static void test_qr()
{
  {
    Symbol s(QRcode_encodeString("abcdefghijk123456789012", 0, QR_ECLEVEL_H,
                                 QR_MODE_8, 0));
    CHECK(s.q != NULL);
    if (s.q != NULL) {
      CHECK((s.q->data[0] & 1) && (s.q->data[24] & 1) &&
            (s.q->data[24 * 25] & 1));
      CHECK(!(s.q->data[7] & 1));
    }
  }
  SYMBOL(QRcode_encodeString("abcdefghijk123456789012", 0, QR_ECLEVEL_H,
                             QR_MODE_8, 0),
         2, 25, 827101827UL);

  // The string API and an explicit numeric QRinput agree module for module.
  Symbol s(QRcode_encodeString("0123456", 0, QR_ECLEVEL_L, QR_MODE_8, 0));
  QRinput *input = QRinput_new2(0, QR_ECLEVEL_L);
  CHECK(input != NULL);
  Symbol via_input(NULL);
  if (input != NULL) {
    CHECK(QRinput_append(input, QR_MODE_NUM, 7,
                         reinterpret_cast<const unsigned char *>("0123456")) ==
          0);
    via_input.q = QRcode_encodeInput(input);
    QRinput_free(input);
  }
  CHECK(s.q != NULL && via_input.q != NULL);
  if (s.q != NULL && via_input.q != NULL)
    CHECK(s.q->width == via_input.q->width &&
          std::memcmp(s.q->data, via_input.q->data,
                      static_cast<std::size_t>(s.q->width) * s.q->width) == 0);
  if (s.q != NULL) CHECK(s.q->version == 1 && s.q->width == 21 &&
                         hash(s.q) == 928289613UL);

  SYMBOL(QRcode_encodeString("HELLO WORLD", 5, QR_ECLEVEL_M, QR_MODE_8, 1), 5,
         37, 3700782567UL);
  SYMBOL(QRcode_encodeString("HELLO WORLD", 0, QR_ECLEVEL_Q, QR_MODE_8, 1), 1,
         21, 4025879585UL);
  SYMBOL(QRcode_encodeString8bit(
             "The quick brown fox jumps over the lazy dog", 0, QR_ECLEVEL_Q),
         4, 33, 1313118896UL);
}

static void test_data_and_kanji()
{
  static const unsigned char binary[] = {0, 1, 2, 0, 255};
  // "nihongo" in Shift_JIS: three double-byte characters.
  static const char sjis[] = "\x93\xfa\x96\x7b\x8c\xea";

  SYMBOL(QRcode_encodeData(5, binary, 0, QR_ECLEVEL_L), 1, 21, 39858179UL);
  SYMBOL(QRcode_encodeString(sjis, 0, QR_ECLEVEL_M, QR_MODE_KANJI, 1), 1, 21,
         2188910533UL);
  // The same bytes in 8-bit mode give a different symbol.
  SYMBOL(QRcode_encodeString8bit(sjis, 0, QR_ECLEVEL_M), 1, 21, 665631745UL);
}

static void test_micro_and_structured()
{
  SYMBOL(QRcode_encodeStringMQR("01234567", 1, QR_ECLEVEL_L, QR_MODE_8, 1), 2,
         13, 3109979406UL);
  SYMBOL(QRcode_encodeStringMQR("hello", 3, QR_ECLEVEL_M, QR_MODE_8, 1), 3, 15,
         426255715UL);

  QRcode_List *list = QRcode_encodeStringStructured(
      "01234567890123456789012345678901234567890123456789012345678901234567890"
      "12345678901234567890123456789012345678901234567890123456789",
      1, QR_ECLEVEL_L, QR_MODE_8, 1);
  CHECK(list != NULL);
  if (list != NULL) {
    CHECK(QRcode_List_size(list) == 4);
    QRcode_List_free(list);
  }
}

static void test_errors()
{
  errno = 0;
  CHECK(QRinput_newMQR(1, QR_ECLEVEL_M) == NULL);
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

int main()
{
  test_version();
  test_qr();
  test_data_and_kanji();
  test_micro_and_structured();
  test_errors();
  if (failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  return 0;
}
