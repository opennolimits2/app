#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/font_face.hpp"
#include "engine/gui/font_lcd_mode.hpp"
#include "engine/gui/glyph_metrics.hpp"
#include "engine/gui/raster_font.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace engine {
struct File;
struct JobState;
}

namespace engine::gui {
struct FreeTypeLibrary;
struct RasterFont;

struct FreeTypeFont : RasterFont {
    FreeTypeFont(FontLcdMode lcd_mode, std::int32_t size, bool antialiasing_flag, bool no_lcd_flag);
    float size() const override;
    float height() const override;
    float line_spacing() const override;
    float ascent() const override;
    void reset_kerning() const override;
    bool load(JobState& job, File* file) override;
    bool glyph_metrics(std::uint32_t character, GlyphMetrics* metrics) const override;
    void begin_glyph() const override;
    void draw_glyph_pixel(std::int32_t x, std::int32_t y, std::uint32_t* pixel, std::uint32_t color, bool swap) const override;

    std::shared_ptr<FontFace> face;
    std::shared_ptr<FreeTypeLibrary> library;
    std::int32_t pixel_size = 0;
    bool antialiasing = false;
    bool no_lcd_smoothing = false;
    mutable bool glyph_loaded = false;
};
}
