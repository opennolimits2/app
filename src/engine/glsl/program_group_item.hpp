#pragma once

#include <cstdint>

namespace engine::lowlevelshader {
enum class ProgramParameterBinding : std::int32_t;
}

namespace engine::glsl {
struct ProgramGroupItem {
    lowlevelshader::ProgramParameterBinding type{};
    std::int32_t parameter_index = 0;
    std::int32_t vector_count = 0;
    std::int32_t uniform_array_start_index = 0;
};
}
