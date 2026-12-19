#pragma once

#include "engine/lowlevelshader/low_level_shader_instruction.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace engine::lowlevelshader {
struct WriteMask {
    std::int32_t component_count = 0;
    std::array<std::uint8_t, 4> components{};

    void append_selected_components(std::string& code) const;
};
}
