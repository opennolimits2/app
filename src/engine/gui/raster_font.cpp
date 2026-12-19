#include "engine/gui/raster_font.hpp"

#include "engine/color.hpp"
#include "engine/gui/glyph_metrics.hpp"
#include "engine/job_state.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace engine::gui {
double RasterFont::clamped_extent(double extended, double fallback) {
    if (extended >= 0.0) {
        return extended;
    }
    return fallback;
}

float RasterFont::text_width(wchar_t const* text, std::size_t length) const {
    GlyphMetrics metrics{};
    reset_kerning();
    if (length == 0) {
        return 0.0f;
    }
    auto const last = length - 1;
    glyph_metrics(static_cast<std::uint32_t>(text[0]), &metrics);
    auto const start = static_cast<double>(metrics.left_bearing) + 0.0;
    auto const covered = clamped_extent(start + static_cast<double>(metrics.width), start);
    auto width = metrics.width > 0.0f ? covered : start;
    if (last != 0 || metrics.advance > 0.0f) {
        width = clamped_extent(width + static_cast<double>(metrics.advance), width);
    }
    for (std::size_t index = 1; index < length; ++index) {
        glyph_metrics(static_cast<std::uint32_t>(text[index]), &metrics);
        auto const offset = width + static_cast<double>(metrics.left_bearing);
        auto const extended = clamped_extent(offset + static_cast<double>(metrics.width), offset);
        width = clamped_extent(extended + static_cast<double>(metrics.kerning), extended);
        if (index < last || metrics.advance > 0.0f) {
            width = clamped_extent(width + static_cast<double>(metrics.advance), width);
        }
    }
    return static_cast<float>(width);
}

RasterFont* RasterFont::as_raster_font() {
    return this;
}
}
