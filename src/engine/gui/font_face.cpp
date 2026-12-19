#include "engine/gui/font_face.hpp"

#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/gui/freetype_library.hpp"
#include "engine/gui/glyph_metrics.hpp"
#include "engine/gui/gui_font.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace engine::gui {
namespace {
enum class DestinationAlphaClass {
    opaque,
    transparent,
    translucent,
};

constexpr float GLYPH_UNIT_SCALE = 0.015625f;
}

void FontFace::blend_glyph_gray(std::uint32_t coverage, std::uint32_t color, PackedColor* destination) {
    if (coverage == 0) {
        return;
    }
    if (coverage == 0xff) {
        destination->set_opaque_color(color);
        return;
    }
    destination->blend_channels(color, coverage, coverage, coverage);
}

bool FontFace::glyph_metrics(std::uint32_t character, GlyphMetrics* metrics) {
    requested_character = character;
    auto const wanted = static_cast<std::int32_t>(character);
    auto found = false;
    auto found_index = std::size_t{0};
    if (glyph_cache[0].character == wanted) {
        found = true;
    } else {
        for (std::size_t index = 1; index < GLYPH_CACHE_SIZE; ++index) {
            if (glyph_cache[index].character == wanted) {
                found = true;
                found_index = index;
                break;
            }
        }
    }
    std::uint32_t glyph_index = 0;
    if (found) {
        auto& entry = glyph_cache[found_index];
        *metrics = entry.metrics;
        glyph_index = entry.glyph_index;
        entry.age = 0x7fffffff;
    }
    for (std::size_t index = 0; index < GLYPH_CACHE_SIZE; ++index) {
        if (found && index == found_index) {
            continue;
        }
        if (glyph_cache[index].age != 0) {
            --glyph_cache[index].age;
        }
    }
    if (!found) {
        glyph_index = FT_Get_Char_Index(face, character);
        if (loaded_character != character) {
            auto const error = FT_Load_Glyph(face, glyph_index, FT_LOAD_DEFAULT);
            if (error != 0) {
                log_error("FreeType: Cannot load glyph: Code %d\n", error);
                metrics->clear();
                return false;
            }
            loaded_character = character;
        }
        auto const& slot_metrics = face->glyph->metrics;
        auto const slot_width = static_cast<float>(slot_metrics.width) * GLYPH_UNIT_SCALE;
        metrics->left_bearing = slot_width;
        auto const bearing = static_cast<float>(slot_metrics.horiBearingX) * GLYPH_UNIT_SCALE;
        metrics->width = bearing;
        auto const scaled_advance = static_cast<float>(slot_metrics.horiAdvance) * GLYPH_UNIT_SCALE;
        auto const advance = scaled_advance - bearing - slot_width;
        metrics->advance = advance;
        auto const widest = bearing > advance ? bearing : advance;
        metrics->pixel_width = static_cast<std::int32_t>(std::ceil(slot_width + widest)) + 1;
        metrics->pixel_height = ascender - descender + 1;
        auto victim = std::size_t{0};
        auto youngest = glyph_cache[0].age;
        for (std::size_t index = 1; index < GLYPH_CACHE_SIZE; ++index) {
            if (glyph_cache[index].age < youngest) {
                youngest = glyph_cache[index].age;
                victim = index;
            }
        }
        auto& entry = glyph_cache[victim];
        entry.character = wanted;
        entry.metrics = *metrics;
        entry.glyph_index = glyph_index;
        entry.age = 0x7fffffff;
    }
    if (has_kerning && previous_glyph != 0) {
        FT_Vector delta = {};
        FT_Get_Kerning(face, previous_glyph, glyph_index, FT_KERNING_DEFAULT, &delta);
        metrics->kerning = static_cast<float>(delta.x) * GLYPH_UNIT_SCALE;
    } else {
        metrics->kerning = 0.0f;
    }
    previous_glyph = glyph_index;
    return true;
}

void FontFace::render_glyph() {
    auto const wanted = requested_character;
    if (wanted != loaded_character) {
        auto* const current = face;
        auto const glyph_index = FT_Get_Char_Index(current, wanted);
        if (loaded_character != wanted) {
            auto const error = FT_Load_Glyph(current, glyph_index, FT_LOAD_DEFAULT);
            if (error != 0) {
                log_error("FreeType: Cannot load glyph: Code %d\n", error);
                return;
            }
            loaded_character = wanted;
        }
    }
    auto* const slot = face->glyph;
    if (slot->format == FT_GLYPH_FORMAT_BITMAP) {
        return;
    }
    auto render_mode = FT_RENDER_MODE_MONO;
    if (scalable && lcd_smoothing) {
        if (lcd_mode == FontLcdMode::horizontal_rgb || lcd_mode == FontLcdMode::horizontal_bgr) {
            render_mode = FT_RENDER_MODE_LCD;
        } else if (lcd_mode == FontLcdMode::vertical_rgb || lcd_mode == FontLcdMode::vertical_bgr) {
            render_mode = FT_RENDER_MODE_LCD_V;
        } else {
            render_mode = FT_RENDER_MODE_NORMAL;
        }
    }
    auto const error = FT_Render_Glyph(slot, render_mode);
    if (error != 0) {
        log_error("FreeType: Cannot render glyph: Code %d\n", error);
    }
}

void FontFace::draw_glyph_pixel(std::int32_t x, std::int32_t y, std::uint32_t* pixel, std::uint32_t color, bool swap) {
    auto const* slot = face->glyph;
    auto const rows = static_cast<std::int32_t>(slot->bitmap.rows);
    auto const bitmap_width = static_cast<std::int32_t>(slot->bitmap.width);
    auto const column = x - slot->bitmap_left;
    auto const row = slot->bitmap_top + y - ascender;
    auto destination = *pixel;
    PackedColor working;
    PackedColor fill;
    if (swap) {
        working.set_swapped_red_and_blue(destination);
        fill.set_swapped_red_and_blue(color);
        destination = working.channels;
    } else {
        working.channels = destination;
        fill.channels = color;
    }
    auto const destination_alpha = destination >> 24;
    auto const alpha_class = destination_alpha == 0xff ? DestinationAlphaClass::opaque
                             : destination_alpha == 0  ? DestinationAlphaClass::transparent
                                                       : DestinationAlphaClass::translucent;
    auto const saved_fill = fill.channels;
    if (alpha_class != DestinationAlphaClass::opaque) {
        working.channels = 0xff000000;
        fill.channels = 0xffffffff;
    }
    auto const& bitmap = slot->bitmap;
    auto const pitch = bitmap.pitch;
    auto const* buffer = bitmap.buffer;
    auto const pixel_mode = bitmap.pixel_mode;
    if (pixel_mode == FT_PIXEL_MODE_LCD || pixel_mode == FT_PIXEL_MODE_LCD_V) {
        auto const mode = lcd_mode;
        std::int32_t index = 0;
        std::int64_t subpixel_stride = 1;
        if (mode == FontLcdMode::vertical_rgb || mode == FontLcdMode::vertical_bgr) {
            if (row < 0) {
                return;
            }
            auto const scaled_row = row * 3;
            if (scaled_row > rows - 3) {
                return;
            }
            if (column < 0 || column >= bitmap_width) {
                return;
            }
            index = pitch * scaled_row + column;
            subpixel_stride = pitch;
        } else {
            if (mode != FontLcdMode::horizontal_rgb && mode != FontLcdMode::horizontal_bgr) {
                return;
            }
            if (column < 0) {
                return;
            }
            auto const scaled_column = column * 3;
            if (scaled_column > bitmap_width - 3) {
                return;
            }
            if (row < 0 || row >= rows) {
                return;
            }
            index = pitch * row + scaled_column;
        }
        auto const* samples = buffer + static_cast<std::int64_t>(index);
        std::uint32_t red = 0;
        std::uint32_t green = 0;
        std::uint32_t blue = 0;
        switch (mode) {
        case FontLcdMode::horizontal_rgb:
            red = samples[0];
            green = samples[1];
            blue = samples[2];
            break;
        case FontLcdMode::horizontal_bgr:
            red = samples[2];
            green = samples[1];
            blue = samples[0];
            break;
        case FontLcdMode::vertical_rgb:
            red = samples[0];
            green = samples[subpixel_stride];
            blue = samples[subpixel_stride * 2];
            break;
        default:
            red = samples[subpixel_stride * 2];
            green = samples[subpixel_stride];
            blue = samples[0];
            break;
        }
        if ((green | red | blue) != 0) {
            if (red == 0xff && green == 0xff && blue == 0xff) {
                working.set_opaque_color(fill.channels);
            } else {
                working.blend_channels(fill.channels, red, green, blue);
            }
        }
    } else if (pixel_mode == FT_PIXEL_MODE_MONO) {
        if (column < 0 || column >= bitmap_width || row < 0 || row >= rows) {
            return;
        }
        auto const byte = buffer[static_cast<std::int64_t>(pitch * row + static_cast<std::int32_t>(static_cast<std::uint32_t>(column) >> 3))];
        auto const bit = (static_cast<std::uint32_t>(byte) >> (7u & ~static_cast<std::uint32_t>(column))) & 1u;
        blend_glyph_gray(bit != 0 ? 0xffu : 0u, fill.channels, &working);
    } else if (pixel_mode == FT_PIXEL_MODE_GRAY) {
        if (column < 0 || column >= bitmap_width || row < 0 || row >= rows) {
            return;
        }
        blend_glyph_gray(buffer[static_cast<std::int64_t>(pitch * row + column)], fill.channels, &working);
    } else {
        return;
    }
    if (alpha_class != DestinationAlphaClass::opaque) {
        auto const mixed = working.channels;
        auto const sum = ((mixed >> 8) & 0xff) + (mixed & 0xff) + ((mixed >> 16) & 0xff);
        auto const average = sum / 3;
        if (alpha_class == DestinationAlphaClass::translucent) {
            working.channels = blend_glyph_color(saved_fill, average << 24, destination);
        } else {
            working.channels = saved_fill;
            working.set_alpha(static_cast<std::uint8_t>(average & 0xff));
        }
    }
    *pixel = swap ? working.swapped_red_and_blue() : working.channels;
}

namespace {
std::uint64_t distance_between(std::int64_t first, std::int64_t second) {
    auto const difference = first - second;
    return static_cast<std::uint64_t>(difference < 0 ? -difference : difference);
}

std::int32_t pixels_from_units(std::int64_t units) {
    return static_cast<std::int32_t>(units / 64);
}
}

FontFace::FontFace(std::shared_ptr<FreeTypeLibrary> const& owner, FT_Face& face_record, std::unique_ptr<std::uint8_t[]>& data, std::size_t data_size, FontLcdMode lcd,
                   std::int32_t size, bool antialiasing_flag, bool no_lcd_flag, FilePath const& file_path)
    : library(owner),
      face(std::exchange(face_record, nullptr)),
      path(file_path),
      file_data(std::move(data)),
      file_size(data_size),
      pixel_size(size),
      lcd_mode(lcd),
      lcd_smoothing(antialiasing_flag),
      antialiasing(antialiasing_flag),
      no_lcd_smoothing(no_lcd_flag) {
    for (auto& entry : glyph_cache) {
        entry.glyph_index = UINT32_MAX;
    }
    has_kerning = (face->face_flags & FT_FACE_FLAG_KERNING) != 0;
    select_size(size);
}

void FontFace::select_size(std::int32_t size) {
    scalable = (face->face_flags & FT_FACE_FLAG_SCALABLE) != 0;
    if (scalable || face->num_fixed_sizes == 0) {
        auto const error = FT_Set_Char_Size(face, 0, static_cast<FT_F26Dot6>(size) << 6, 0, 0);
        if (error != 0) {
            log_error("FreeType: Cannot set pixel size %d for '%s'\n", size, face->family_name);
        } else {
            applied_size = size;
        }
    } else if (face->num_fixed_sizes >= 1) {
        auto const target = static_cast<std::int64_t>(size) << 6;
        auto best_height = std::int64_t{0};
        auto best_index = -1;
        for (std::int32_t index = 0; index < face->num_fixed_sizes; ++index) {
            auto const height = face->available_sizes[index].y_ppem;
            if (best_index == -1 || distance_between(height, target) < distance_between(best_height, target)) {
                best_height = height;
                best_index = index;
            }
        }
        if (best_index != -1) {
            auto const error = FT_Select_Size(face, best_index);
            if (error != 0) {
                log_error("FreeType: Cannot select size for '%s'\n", face->family_name);
            } else {
                applied_size = pixels_from_units(best_height);
            }
        }
    }
    ascender = pixels_from_units(face->size->metrics.ascender);
    descender = pixels_from_units(face->size->metrics.descender);
    underline_position = static_cast<float>(face->underline_position) * 0.015625f;
    auto const thickness = static_cast<std::int32_t>(face->underline_thickness);
    underline_thickness = thickness / 64;
}

FontFace::~FontFace() {
    std::erase_if(library->faces, is_expired);
    if (auto* record = std::exchange(face, nullptr); record != nullptr) {
        FT_Done_Face(record);
    }
    library.reset();
}
}
