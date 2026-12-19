#include "engine/utf8_encoding.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
void Utf8Encoding::append_to(std::string& text) const {
    text.insert(text.size(), reinterpret_cast<char const*>(bytes.data()), static_cast<std::size_t>(static_cast<std::int64_t>(count)));
}

std::int32_t Utf8Encoding::encode(std::int32_t code_point) {
    auto value = static_cast<std::uint32_t>(code_point);
    if (code_point <= 0x7f) {
        bytes[0] = static_cast<std::uint8_t>(value);
        count = 1;
        return 1;
    }
    if (value <= 0x7ff) {
        bytes[0] = static_cast<std::uint8_t>((value >> 6) - 0x40);
        bytes[1] = static_cast<std::uint8_t>(0x80 | (value & 0x3f));
        count = 2;
        return 2;
    }
    if ((value >> 16) != 0) {
        count = 0;
        return 0;
    }
    bytes[0] = static_cast<std::uint8_t>((value >> 12) - 0x20);
    bytes[1] = static_cast<std::uint8_t>(0x80 | ((value >> 6) & 0x3f));
    bytes[2] = static_cast<std::uint8_t>(0x80 | (value & 0x3f));
    count = 3;
    return 3;
}

std::int32_t Utf8Encoding::encode_code_point(std::uint32_t code_point) {
    if (code_point <= 0x7f) {
        bytes[0] = static_cast<std::uint8_t>(code_point);
        count = 1;
        return 1;
    }
    if (code_point <= 0x7ff) {
        bytes[0] = static_cast<std::uint8_t>((code_point >> 6) - 0x40);
        bytes[1] = static_cast<std::uint8_t>(0x80 | (code_point & 0x3f));
        count = 2;
        return 2;
    }
    auto const plane = code_point >> 16;
    if (plane == 0) {
        bytes[0] = static_cast<std::uint8_t>((code_point >> 12) - 0x20);
        bytes[1] = static_cast<std::uint8_t>(0x80 | ((code_point >> 6) & 0x3f));
        bytes[2] = static_cast<std::uint8_t>(0x80 | (code_point & 0x3f));
        count = 3;
        return 3;
    }
    if (plane > 0x10) {
        count = 0;
        return 0;
    }
    bytes[0] = static_cast<std::uint8_t>((code_point >> 18) - 0x10);
    bytes[1] = static_cast<std::uint8_t>(0x80 | ((code_point >> 12) & 0x3f));
    bytes[2] = static_cast<std::uint8_t>(0x80 | ((code_point >> 6) & 0x3f));
    bytes[3] = static_cast<std::uint8_t>(0x80 | (code_point & 0x3f));
    count = 4;
    return 4;
}
}
