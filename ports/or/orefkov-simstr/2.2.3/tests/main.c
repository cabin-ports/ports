#include <simstr/simple_unicode.h>

int main(void)
{
    if (simpleUnicodeUpper(0x00e9) != 0x00c9 || simpleUnicodeLower(0x00c9) != 0x00e9)
        return 1;
    if (simpleUnicodeFold(0x03c2) != 0x03c3 || simpleUnicodeTitle(0x01c6) != 0x01c5)
        return 2;

    uint16_t *units = 0;
    int length = 0;
    if (simpleUnicodeUnacc(0xfb01, &units, &length) != 'f' ||
        length != 2 || !units || units[0] != 'f' || units[1] != 'i')
        return 3;
    if (simpleUnicodeUnacc('A', &units, &length) != 'A' || length != 0 || units)
        return 4;
    return 0;
}
