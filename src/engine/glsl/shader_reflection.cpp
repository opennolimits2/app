#include "engine/glsl/shader_reflection.hpp"

#include <cstdint>

namespace engine::glsl {
void ShaderReflection::clear() {
    bindings.clear();
    parameters.clear();
    uniform_groups.clear();
}

void ShaderReflection::add_parameter(lowlevelshader::ProgramParameterBinding state, std::int32_t count, std::int32_t index) {
    for (auto const& parameter : parameters) {
        if (parameter.state == state && parameter.register_index == static_cast<std::uint32_t>(index) &&
            parameter.register_count == static_cast<std::uint32_t>(count)) {
            return;
        }
    }
    parameters.push_back({.state = state,
                          .register_index = static_cast<std::uint32_t>(index),
                          .register_count = static_cast<std::uint32_t>(count)});
}
}
