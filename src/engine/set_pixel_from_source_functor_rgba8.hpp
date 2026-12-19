#pragma once

#include "engine/bitmap.hpp"
#include "engine/set_pixel_from_source_functor.hpp"

#include <cstdint>
#include <vector>

namespace engine::PNG {
struct SetPixelFromSourceFunctorRGBA8 : SetPixelFromSourceFunctor {
    explicit SetPixelFromSourceFunctorRGBA8(std::int32_t bit_depth);
    void set_pixel(Bitmap* bitmap, std::int32_t x, std::int32_t y, std::uint8_t const* source, std::int32_t index) const override;
    void set_row(Bitmap* bitmap, std::int32_t width, std::int32_t y, std::uint8_t const* source) const override;
};
}
