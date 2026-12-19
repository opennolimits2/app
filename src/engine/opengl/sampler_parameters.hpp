#pragma once

#include <cstdint>

namespace engine::opengl {

enum class TextureParameterMode : std::uint8_t {
    plain = 0,
    cube_map = 1,
    depth = 2,
    depth_compare = 3,
};

enum class TextureFilter : std::int8_t {
    point = -2,
    linear = -1,
    bilinear = 0,
    trilinear = 1,
    anisotropic = 2,
};

}
