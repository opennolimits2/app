#pragma once

#include "engine/temp_memory.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace engine {
struct Utf16Encoding {
    std::int32_t count = 0;
    std::array<std::uint16_t, 2> units{};

    std::int32_t encode_utf16(std::uint32_t code_point);
};
}
