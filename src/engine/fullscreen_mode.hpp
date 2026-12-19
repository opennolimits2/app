#pragma once

#include <cstdint>

namespace engine {

enum class FullscreenMode : std::uint8_t {
    windowed = 0,
    native = 1,
    exclusive = 2,
};

}
