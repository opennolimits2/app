#pragma once

#include "engine/lowlevelshader/low_level_shader_expression.hpp"

#include <array>
#include <cstdint>
#include <set>

namespace engine::lowlevelshader {
struct ResolvedRegister {
    char const* name = nullptr;
    std::uint8_t type = 0;
    std::array<std::uint8_t, 4> swizzle{};

    std::array<std::uint8_t, 4> composed_swizzle(std::array<std::uint8_t, 4> const& applied_swizzle) const;

private:
    std::uint8_t composed_component(std::uint8_t component, bool first) const;
};
}
