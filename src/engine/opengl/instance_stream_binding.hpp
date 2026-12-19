#pragma once

#include "engine/opengl/opengl_renderer.hpp"

#include <cstdint>

namespace engine::opengl {
struct InstanceStreamBinding {
    GLuint buffer = 0;
    std::uint32_t offset = 0;
    std::int32_t instances = 0;

    static InstanceStreamBinding& instance();
};
}
