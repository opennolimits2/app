#pragma once

#include <cstdint>

namespace engine {

enum class PixelFormat : std::uint8_t {
    none = 0,
    luminance8 = 1,
    luminance8_alpha8 = 2,
    luminance16 = 3,
    r8 = 4,
    rg8 = 5,
    r16 = 6,
    bgr5x1 = 7,
    bgr5a1 = 8,
    rgbx8 = 9,
    rgba8 = 10,
    bgra8 = 11,
    rgb10a2 = 12,
    rg16_float = 13,
    rgba16_float = 14,
    r32_float = 15,
    rg32_float = 16,
    rgba32_float = 17,
    depth16 = 18,
    depth24 = 19,
    depth32_float = 20,
    depth24_stencil8 = 21,
    dxt1 = 22,
    dxt1a = 23,
    dxt3 = 24,
    dxt5 = 25,
    bc4 = 26,
    bc5 = 27,
};

inline bool is_depth_format(PixelFormat format) {
    return static_cast<std::uint32_t>(format) - static_cast<std::uint32_t>(PixelFormat::depth16) < 4;
}

}
