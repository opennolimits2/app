#pragma once

#include "engine/gui/gui_font.hpp"

#include <cstdint>

namespace engine::sdl {
struct ConsoleTextColor {
    float red = 0.0f;
    float green = 0.0f;
    float blue = 0.0f;
    float alpha = 1.0f;

    std::uint32_t packed() const;
};
}
