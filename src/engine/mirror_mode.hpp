#pragma once

#include <cstdint>

namespace engine {
enum class MirrorMode : std::uint8_t {
    fit = 0,
    left_eye = 1,
    right_eye = 2,
    stretched = 3,
};
}
