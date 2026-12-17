#include <ngtcp2/ngtcp2.h>

#include <cstring>

int main() {
    const auto* info = ngtcp2_version(0);
    if (!info || info->version_num != 0x011a00 || std::strcmp(info->version_str, "1.26.0") != 0)
        return 1;

    const uint32_t preferred[] = {NGTCP2_PROTO_VER_V2, NGTCP2_PROTO_VER_V1};
    const uint32_t offered[] = {NGTCP2_PROTO_VER_V1, NGTCP2_PROTO_VER_V2};
    if (ngtcp2_select_version(preferred, 2, offered, 2) != NGTCP2_PROTO_VER_V2)
        return 2;
    if (ngtcp2_select_version(preferred, 1, offered, 1) != 0)
        return 3;
    return 0;
}
