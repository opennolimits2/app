#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/font_lcd_mode.hpp"
#include "engine/gui/glyph_metrics.hpp"
#include "engine/gui/gui_font.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <freetype/freetype.h>
#include <memory>
#include <type_traits>

namespace engine::gui {
struct FreeTypeLibrary;

struct FontFace {
    std::array<GlyphCacheEntry, GLYPH_CACHE_SIZE> glyph_cache;
    std::shared_ptr<FreeTypeLibrary> library;
    FT_Face face = nullptr;
    FilePath path;
    std::unique_ptr<std::uint8_t[]> file_data;
    std::size_t file_size = 0;
    std::int32_t applied_size = 0;
    std::int32_t pixel_size = 0;
    std::int32_t ascender = 0;
    std::int32_t descender = 0;
    float underline_position = 0.0f;
    std::int32_t underline_thickness = 0;
    std::uint32_t previous_glyph = 0;
    std::uint32_t requested_character = 0;
    std::uint32_t loaded_character = 0;
    FontLcdMode lcd_mode = FontLcdMode::none;
    bool scalable = false;
    bool lcd_smoothing = false;
    bool antialiasing = false;
    bool no_lcd_smoothing = false;
    bool has_kerning = false;

    FontFace(std::shared_ptr<FreeTypeLibrary> const& owner, FT_Face& face_record, std::unique_ptr<std::uint8_t[]>& data, std::size_t data_size, FontLcdMode lcd,
             std::int32_t size, bool antialiasing_flag, bool no_lcd_flag, FilePath const& file_path);
    FontFace(FontFace const&) = delete;
    FontFace& operator=(FontFace const&) = delete;
    ~FontFace();
    void select_size(std::int32_t size);
    bool glyph_metrics(std::uint32_t character, GlyphMetrics* metrics);
    void render_glyph();
    void draw_glyph_pixel(std::int32_t x, std::int32_t y, std::uint32_t* pixel, std::uint32_t color, bool swap);

private:
    static void blend_glyph_gray(std::uint32_t coverage, std::uint32_t color, PackedColor* destination);
};
}
