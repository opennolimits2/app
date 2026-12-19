#include "engine/crc32.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
namespace {
}

std::uint32_t Crc32::initialize(std::uint32_t polynomial) {
    for (std::uint32_t index = 0; index < table.size(); ++index) {
        auto value = index;
        for (auto bit = 0; bit < 8; ++bit) {
            value = (value & 1) != 0 ? (value >> 1) ^ polynomial : value >> 1;
        }
        table[index] = value;
    }
    return reset();
}

std::uint32_t Crc32::reset() {
    state = UINT32_MAX;
    return UINT32_MAX;
}

std::uint32_t Crc32::update(std::uint8_t const* data, std::size_t size) {
    auto value = state;
    for (std::size_t index = 0; index < size; ++index) {
        value = table[(data[index] ^ value) & 0xff] ^ (value >> 8);
    }
    state = value;
    return ~value;
}
}
