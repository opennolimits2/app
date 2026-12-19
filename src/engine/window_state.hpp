#pragma once

#include <cstdint>

namespace engine {

enum class WindowState : std::uint8_t {
    normal = 0,
    maximized = 1,
    minimized = 2,
};

}
