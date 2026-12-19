#pragma once

#include "engine/gui/font.hpp"
#include "engine/gui/gui_font_cache.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/sdl/console_text_color.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace engine::sdl {

struct ConsoleTextRun {
    std::size_t end = 0;
    ConsoleTextColor color;
};

struct ConsoleLineFragment {
    std::size_t begin = 0;
    std::size_t end = 0;
};

struct ConsoleCharacter {
    std::size_t index = 0;
    std::size_t units = 0;
    std::uint32_t code_point = 0;
    double x = 0.0;
    double advance = 0.0;
};

struct ConsoleViewRectangle {
    double x = 0.0;
    double y = 0.0;
    double width = 0.0;
    double height = 0.0;
};

struct ConsoleTextRange {
    std::size_t begin = 0;
    std::size_t end = 0;
};

}
