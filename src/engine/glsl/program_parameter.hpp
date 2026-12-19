#pragma once

#include <cstdint>

namespace engine::lowlevelshader {
enum class ProgramParameterBinding : std::int32_t;
}

namespace engine::glsl {
struct ProgramParameter {
    lowlevelshader::ProgramParameterBinding state{};
    std::uint32_t register_index = 0;
    std::uint32_t register_count = 0;
};
}
