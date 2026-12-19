#pragma once

#include "engine/temp_memory.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct Utf8Encoding {
    std::int32_t count = 0;
    std::array<std::uint8_t, 4> bytes{};

    void append_to(std::string& text) const;
    std::int32_t encode(std::int32_t code_point);
    std::int32_t encode_code_point(std::uint32_t code_point);
};
}
