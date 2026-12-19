#include "engine/lowlevelshader/resolved_register.hpp"

#include "engine/lowlevelshader/low_level_shader_parser.hpp"

#include <array>
#include <cstdint>

namespace engine::lowlevelshader {
std::uint8_t ResolvedRegister::composed_component(std::uint8_t component, bool first) const {
    auto const valid = first ? component < 5 : component >= 1 && component <= 4;
    if (!valid) {
        return type;
    }
    return swizzle[static_cast<std::uint8_t>(component - 1)];
}

std::array<std::uint8_t, 4> ResolvedRegister::composed_swizzle(std::array<std::uint8_t, 4> const& applied_swizzle) const {
    if (swizzle[0] == 0) {
        return applied_swizzle;
    }
    if (applied_swizzle[0] == 0) {
        return swizzle;
    }
    std::array<std::uint8_t, 4> const components = {
        composed_component(applied_swizzle[0], true),
        composed_component(applied_swizzle[1], false),
        composed_component(applied_swizzle[2], false),
        composed_component(applied_swizzle[3], false),
    };
    if (components == std::array<std::uint8_t, 4>{1, 2, 3, 4}) {
        return {};
    }
    if (components[0] == components[1] && components[0] == components[2] && components[0] == components[3]) {
        return {components[0], components[0], components[0], components[0]};
    }
    return components;
}
}
