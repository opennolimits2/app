#pragma once

#include <cstdint>

namespace engine::glsl {
enum class ShaderType : std::uint8_t {
    vertex = 0,
    fragment = 1,
};
}
