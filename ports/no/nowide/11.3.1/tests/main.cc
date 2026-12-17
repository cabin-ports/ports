#include <nowide/args.hpp>
#include <nowide/convert.hpp>
#include <nowide/cstdio.hpp>
#include <nowide/cstdlib.hpp>
#include <nowide/fstream.hpp>
#include <nowide/stat.hpp>

#include <cstdio>
#include <string>

int main(int argc, char** argv) {
    nowide::args args(argc, argv);
    if (argc < 1 || !argv || !argv[0] || !*argv[0] || argv[argc]) return 1;

    const std::string utf8 = "\xE2\x82\xAC-\xF0\x9F\x9A\x80";
    const std::wstring wide = L"\u20AC-\U0001F680";
    if (nowide::widen(utf8) != wide || nowide::narrow(wide) != utf8) return 2;
    if (nowide::widen("a\xFFz\xE2\x82") != L"a\uFFFDz\uFFFD") return 3;

    const char* key = "CABIN_STANDALONE_NOWIDE";
    if (nowide::setenv(key, utf8.c_str(), 1) != 0) return 4;
    const char* value = nowide::getenv(key);
    if (!value || value != utf8) return 5;
    if (nowide::unsetenv(key) != 0 || nowide::getenv(key)) return 6;

    const std::string path = "nowide-" + utf8 + ".txt";
    std::FILE* file = nowide::fopen(path.c_str(), "wbx");
    if (!file) return 7;
    const auto written = std::fwrite(utf8.data(), 1, utf8.size(), file);
    const bool saved = std::fclose(file) == 0 && written == utf8.size();
    nowide::stat_t info;
    const bool sized = nowide::stat(path.c_str(), &info) == 0 &&
                       static_cast<std::size_t>(info.st_size) == utf8.size();
    std::string contents;
    {
        nowide::ifstream in(path, std::ios::binary);
        std::getline(in, contents);
    }
    if (nowide::remove(path.c_str()) != 0) return 8;
    return saved && sized && contents == utf8 ? 0 : 9;
}
