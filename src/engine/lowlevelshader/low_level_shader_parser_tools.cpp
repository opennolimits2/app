#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"

#include "engine/lowlevelshader/low_level_shader_parser.hpp"

#include <array>
#include <cstdint>

namespace engine::lowlevelshader {
char const* value_type_name(ValueType type) {
    auto const index = static_cast<std::uint32_t>(type) - 1;
    if (index <= 0xb) {
        return value_type_names()[static_cast<std::int8_t>(index)];
    }
    return invalid_value_type_name();
}
}

namespace engine::lowlevelshader {
char const* empty_identifier() {
    return empty_interned_text();
}

std::array<char const*, 12> const& value_type_names() {
    static constexpr std::array<char const*, 12> NAMES = {
        "void",    "vec4",        "float",     "address",     "invalid",     "constexpr float",
        "msfetch", "repeatcount", "Sampler2D", "SamplerCube", "SamplerShadow", "Sampler2DMS",
    };
    return NAMES;
}

char const* invalid_value_type_name() {
    return value_type_names()[4];
}
}
