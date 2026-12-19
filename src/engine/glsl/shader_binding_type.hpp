#pragma once

#include <cstdint>

namespace engine::glsl {
enum class ShaderBindingType : std::int32_t {
    attribute = 1,
    sampler = 2,
};
}
