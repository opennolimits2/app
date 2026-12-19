#pragma once

#include "engine/glsl/program_parameter.hpp"
#include "engine/glsl/shader_binding.hpp"
#include "engine/glsl/shader_uniform_group.hpp"

#include <cstdint>
#include <vector>

namespace engine::glsl {
struct ShaderReflection {
    std::vector<ShaderBinding> bindings;
    std::vector<ProgramParameter> parameters;
    std::vector<ShaderUniformGroup> uniform_groups;

    void clear();
    void add_parameter(lowlevelshader::ProgramParameterBinding state, std::int32_t count, std::int32_t index);
};
}
