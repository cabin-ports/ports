#include <cstdio>
#include <string>

#include <faker-cxx/faker.h>

static int failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      std::printf("FAILED line %d: %s\n", __LINE__, #cond);            \
      ++failures;                                                      \
    }                                                                  \
  } while (0)

int main() {
  CHECK(faker::crypto::sha256("hello world") ==
        "b94d27b9934d3e08a52e52d7da7dabfac484efe37a5380ee9088f7ace2efcde9");
  CHECK(faker::crypto::md5("hello world") ==
        "5eb63bbbe01eeed093cb22bb8f5acdc3");
  CHECK(std::string(FAKER_CXX_VERSION) == "4.4.1");
  CHECK(FAKER_CXX_VERSION_MAJOR == 4 && FAKER_CXX_VERSION_MINOR == 4 &&
        FAKER_CXX_VERSION_PATCH == 1);

  faker::setSeed(42);
  const int a = faker::number::integer(0, 1000000);
  const int b = faker::number::integer(0, 1000000);
  faker::setSeed(42);
  CHECK(faker::number::integer(0, 1000000) == a);
  CHECK(faker::number::integer(0, 1000000) == b);
  for (int i = 0; i < 1000; ++i) {
    const int n = faker::number::integer(3, 5);
    CHECK(n >= 3 && n <= 5);
    CHECK(faker::number::integer(7, 7) == 7);
  }

  const std::string uuid = faker::string::uuidV4();
  CHECK(uuid.size() == 36);
  CHECK(uuid[8] == '-' && uuid[13] == '-' && uuid[18] == '-' &&
        uuid[23] == '-');
  CHECK(uuid[14] == '4');
  CHECK(std::string("89ab").find(uuid[19]) != std::string::npos);

  // education.cpp is outside upstream's CMake source list.
  CHECK(!faker::education::school().empty());

  return failures == 0 ? 0 : 1;
}
