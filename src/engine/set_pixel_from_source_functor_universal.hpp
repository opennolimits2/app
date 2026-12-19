#pragma once

#include "engine/bitmap.hpp"
#include "engine/png.hpp"
#include "engine/set_pixel_from_source_functor.hpp"

#include <cstdint>
#include <vector>

namespace engine::PNG {
struct SetPixelFromSourceFunctorUniversal : SetPixelFromSourceFunctor {
    std::uint8_t is_palette = 0;
    std::int32_t palette_count = 0;
    std::uint8_t const* palette = nullptr;
    Transparency const* transparency = nullptr;

    SetPixelFromSourceFunctorUniversal(std::int32_t channels, std::int32_t bit_depth, std::uint8_t is_palette,
                                       std::int32_t palette_count, std::uint8_t const* palette, Transparency const* transparency);
    void set_pixel(Bitmap* bitmap, std::int32_t x, std::int32_t y, std::uint8_t const* source, std::int32_t index) const override;
    std::uint32_t palette_color(std::uint32_t entry) const;
};
}
