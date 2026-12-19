#include "engine/utf16_encoding.hpp"

#include <array>
#include <cstdint>

namespace engine {
std::int32_t Utf16Encoding::encode_utf16(std::uint32_t code_point) {
    if ((code_point >> 11) <= 0x1a || (code_point & 0xffffe000) == 0xe000) {
        units[0] = static_cast<std::uint16_t>(code_point);
        count = 1;
        return 1;
    }
    if (((code_point - 0x10000) >> 20) != 0) {
        count = 0;
        return 0;
    }
    units[0] = static_cast<std::uint16_t>(0xd800 | (((code_point + 0xf0000) >> 10) & 0x3ff));
    units[1] = static_cast<std::uint16_t>(0xdc00 | (code_point & 0x3ff));
    count = 2;
    return 2;
}
}
