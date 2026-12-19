#pragma once

#include "engine/sdl/native_window.hpp"

#include <cstdint>

namespace engine::sdl {

std::int32_t maximum_multisample_samples();
std::int32_t install_default_framebuffer(NativeWindow const& window, std::int32_t requested_samples);
struct PresentedBindings {
    unsigned int draw = 0;
    unsigned int read = 0;

    void restore() const;
};

PresentedBindings present_default_framebuffer();

void release_default_framebuffer();

}
