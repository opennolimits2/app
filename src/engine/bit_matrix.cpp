#include "engine/bit_matrix.hpp"

#include <cstdint>

namespace engine {
void BitMatrix::clear() {
    words = {};
    width = 0;
    height = 0;
}

void BitMatrix::resize(std::int32_t new_width, std::int32_t new_height) {
    if (width == new_width && height == new_height) {
        return;
    }
    words = {};
    if (new_width < 1 || new_height < 1) {
        width = 0;
        height = 0;
        return;
    }
    auto const area = static_cast<std::uint64_t>(static_cast<std::uint32_t>(new_height)) * static_cast<std::uint32_t>(new_width);
    words.assign((area + 0x1f) >> 5, 0);
    width = new_width;
    height = new_height;
}

bool BitMatrix::get(std::int32_t x, std::int32_t y) const {
    auto const index = static_cast<std::uint32_t>(width * y + x);
    return ((words[index >> 5] >> (index & 31)) & 1) != 0;
}

void BitMatrix::set(std::int32_t x, std::int32_t y, bool value) {
    auto const index = static_cast<std::uint32_t>(width * y + x);
    auto const bit = std::uint32_t{1} << (index & 31);
    auto& word = words[index >> 5];
    word = (word & ~bit) | (value ? bit : 0);
}
}
