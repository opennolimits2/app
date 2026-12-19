#pragma once

#include "engine/glsl/shader_binding_type.hpp"

#include <cstdint>
#include <string>

namespace engine::glsl {
struct ShaderBinding {
    std::string name;
    std::int32_t value = 0;
    ShaderBindingType type{};
};
}
