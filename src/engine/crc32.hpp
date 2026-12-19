#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

struct Crc32 {
    std::array<std::uint32_t, 256> table = {};
    std::uint32_t state = 0;

    std::uint32_t initialize(std::uint32_t polynomial);
    std::uint32_t reset();
    std::uint32_t update(std::uint8_t const* data, std::size_t size);
};

}
