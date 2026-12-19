#pragma once

#include <cstdint>

namespace engine::sdl {

struct SDLOpenGLWindow {
    void* context = nullptr;
    std::int32_t stencil_size = 0;
    std::int32_t multisample_samples = 0;
    std::uint8_t multisample_mode = 0;
    bool accelerated = false;
    bool double_buffered = false;
    bool multisample_supported = false;
    bool multisample_enabled = false;
};

}
