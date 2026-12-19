#pragma once

#include "engine/bitmap.hpp"

#include <cstdint>
#include <vector>

namespace engine::PNG {
struct SetPixelFromSourceFunctor {
    std::int32_t channels = 0;
    std::int32_t bit_depth = 0;

    SetPixelFromSourceFunctor(std::int32_t channels, std::int32_t bit_depth);
    virtual ~SetPixelFromSourceFunctor() = default;
    virtual void set_pixel(Bitmap* bitmap, std::int32_t x, std::int32_t y, std::uint8_t const* source, std::int32_t index) const = 0;
    virtual void set_row(Bitmap* bitmap, std::int32_t width, std::int32_t y, std::uint8_t const* source) const;
};
}
