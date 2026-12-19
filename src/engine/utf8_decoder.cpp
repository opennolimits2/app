#include "engine/utf8_decoder.hpp"

#include <cstdint>

namespace engine {
std::uint32_t Utf8Decoder::next() {
    auto const* bytes = reinterpret_cast<std::uint8_t const*>(cursor);
    if (bytes == nullptr) {
        invalid = true;
        return 0;
    }
    std::uint32_t lead = bytes[0];
    if (lead == 0) {
        cursor = nullptr;
        return 0;
    }
    if ((lead & 0x80) == 0) {
        cursor += 1;
        return lead;
    }
    if ((lead & 0xe0) == 0xc0) {
        std::uint32_t second = bytes[1];
        if (second == 0) {
            invalid = true;
            return 0;
        }
        cursor += 2;
        return (second & 0xc0) != 0x80 ? '?' : second + (lead << 6) - 0x3080;
    }
    if ((lead & 0xf0) == 0xe0) {
        std::uint32_t second = bytes[1];
        if (second == 0) {
            invalid = true;
            return 0;
        }
        std::uint32_t third = bytes[2];
        if (third == 0) {
            invalid = true;
            return 0;
        }
        cursor += 3;
        if ((second & 0xc0) != 0x80 || (third & 0xc0) != 0x80) {
            return '?';
        }
        return (lead << 12) + (second << 6) + third - 0xe2080;
    }
    if ((lead & 0xf8) == 0xf0) {
        std::uint32_t second = bytes[1];
        if (second == 0) {
            invalid = true;
            return 0;
        }
        std::uint32_t third = bytes[2];
        if (third == 0) {
            invalid = true;
            return 0;
        }
        std::uint32_t fourth = bytes[3];
        if (fourth == 0) {
            invalid = true;
            return 0;
        }
        cursor += 4;
        if ((second & 0xc0) != 0x80 || (third & 0xc0) != 0x80 || (fourth & 0xc0) != 0x80) {
            return '?';
        }
        return (lead << 18) + (second << 12) + (third << 6) + fourth - 0x3c82080;
    }
    cursor += 1;
    return '?';
}
}
