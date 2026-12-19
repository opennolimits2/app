#pragma once

#include <cstdint>

namespace engine {

enum class RendererBackend : std::uint8_t {
    automatic = 0,
    opengl = 1,
    direct3d_11 = 2,
    vulkan = 3,
};

}
