#include <simstr/sstring.h>
#include <simdutf.h>

int main()
{
    constexpr char original[] = "caf\xc3\xa9/\xf0\x9f\x8c\x8d";
    simstr::lstringa<10> text{original};
    const simstr::stringu utf16{text};
    if (utf16 != u"caf\u00e9/\U0001f30d")
        return 1;
    const simstr::stringuu utf32{utf16};
    if (utf32 != U"caf\u00e9/\U0001f30d" || simstr::stringa{utf32} != original)
        return 2;

    text.replace("/", " -> ").upper();
    if (text != "CAF\xc3\x89 -> \xf0\x9f\x8c\x8d" ||
        simdutf::count_utf8(text.symbols(), text.length()) != 9)
        return 3;
    return 0;
}
