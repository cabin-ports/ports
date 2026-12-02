#include <ini/ini.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#define CHECK(c)                                                    \
  do {                                                              \
    if (!(c)) {                                                     \
      std::cerr << "check failed at line " << __LINE__ << ": " #c "\n"; \
      return 1;                                                     \
    }                                                               \
  } while (0)

template <typename F>
static bool Throws(F f) {
  try {
    f();
  } catch (const std::runtime_error&) {
    return true;
  }
  return false;
}

int main() {
  auto r = inih::INIReader::FromString(
      "[s]\nint = 42\nneg = -7\nf = 1.5\nb = Yes\nvec = 1 2 3\n"
      "name = hello world ; comment\n[t]\nk=v\n");

  CHECK(r.Get<int>("s", "int") == 42);
  CHECK(r.Get<int>("s", "neg") == -7);
  CHECK(r.Get<double>("s", "f") == 1.5);
  CHECK(r.Get<bool>("s", "b") == true);
  CHECK((r.GetVector<int>("s", "vec") == std::vector<int>{1, 2, 3}));
  CHECK(r.Get<std::string>("s", "name") == "hello world");
  CHECK((r.Sections() == std::set<std::string>{"s", "t"}));
  CHECK(r.Get<int>("s", "missing", 5) == 5);

  CHECK(Throws([&] { r.Get<int>("s", "missing"); }));
  CHECK(Throws([&] { r.Get<int>("s", "name"); }));
  CHECK(Throws([] { inih::INIReader::FromString("[s\nx"); }));

  r.InsertEntry("u", "n", 3);
  const std::string path =
      (std::filesystem::temp_directory_path() / "cabin-ini-cpp-test.ini")
          .string();
  std::filesystem::remove(path);
  inih::INIWriter::write(path, r);
  std::string text;
  {
    std::ifstream in(path);  // text mode: the writer emits CRLF on Windows
    text.assign(std::istreambuf_iterator<char>(in), {});
  }
  const bool second_throws = Throws([&] { inih::INIWriter::write(path, r); });
  std::filesystem::remove(path);

  CHECK(text ==
        "[s]\nb=Yes\nf=1.5\nint=42\nname=hello world\nneg=-7\nvec=1 2 3\n"
        "[t]\nk=v\n[u]\nn=3\n");
  CHECK(second_throws);
  return 0;
}
