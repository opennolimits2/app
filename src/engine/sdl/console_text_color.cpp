#include "engine/sdl/console_text_color.hpp"

#include "engine/file_system.hpp"
#include "engine/sdl/sdl_native_console_window.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace engine::sdl {
namespace {
std::uint32_t channel_value(float value) {
    return static_cast<std::uint32_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
}
}

std::uint32_t ConsoleTextColor::packed() const {
    return 0xff000000u | (channel_value(red) << 16) | (channel_value(green) << 8) | channel_value(blue);
}
}
