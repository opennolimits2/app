#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/glyph_metrics.hpp"

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace engine {
struct File;
struct JobState;
}

namespace engine::gui {
struct RasterFont;

struct RasterFont : Font {
    float text_width(wchar_t const* text, std::size_t length) const override;
    RasterFont* as_raster_font() override;
    virtual void reset_kerning() const = 0;
    virtual bool load(JobState& job, File* file) = 0;
    virtual bool glyph_metrics(std::uint32_t character, GlyphMetrics* metrics) const = 0;
    virtual void begin_glyph() const = 0;
    virtual void draw_glyph_pixel(std::int32_t x, std::int32_t y, std::uint32_t* pixel, std::uint32_t color, bool swap) const = 0;

private:
    static double clamped_extent(double extended, double fallback);
};
}
