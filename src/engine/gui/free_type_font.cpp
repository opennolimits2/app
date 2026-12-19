#include "engine/gui/free_type_font.hpp"

#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/gui/font_face.hpp"
#include "engine/gui/freetype_library.hpp"
#include "engine/gui/glyph_metrics.hpp"
#include "engine/job_state.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine::gui {
void FreeTypeFont::reset_kerning() const {
    auto* current = face.get();
    if (current == nullptr) {
        return;
    }
    current->previous_glyph = 0;
    glyph_loaded = false;
}

bool FreeTypeFont::glyph_metrics(std::uint32_t character, GlyphMetrics* metrics) const {
    auto* current = face.get();
    if (current == nullptr) {
        metrics->clear();
        return false;
    }
    auto const loaded = current->glyph_metrics(character, metrics);
    glyph_loaded = loaded;
    return loaded;
}

void FreeTypeFont::begin_glyph() const {
    auto* current = face.get();
    if (current == nullptr || !glyph_loaded) {
        return;
    }
    current->render_glyph();
}

void FreeTypeFont::draw_glyph_pixel(std::int32_t x, std::int32_t y, std::uint32_t* pixel, std::uint32_t color, bool swap) const {
    auto* current = face.get();
    if (current == nullptr) {
        return;
    }
    current->draw_glyph_pixel(x, y, pixel, color, swap);
}

float FreeTypeFont::size() const {
    return static_cast<float>(pixel_size);
}

float FreeTypeFont::height() const {
    if (face == nullptr) {
        return 0.0f;
    }
    return static_cast<float>(face->ascender - face->descender);
}

float FreeTypeFont::ascent() const {
    if (face == nullptr) {
        return 0.0f;
    }
    return static_cast<float>(face->ascender);
}

float FreeTypeFont::line_spacing() const {
    if (face == nullptr) {
        return 0.0f;
    }
    return height();
}

FreeTypeFont::FreeTypeFont(FontLcdMode lcd_mode, std::int32_t size, bool antialiasing_flag, bool no_lcd_flag)
    : pixel_size(size), antialiasing(antialiasing_flag), no_lcd_smoothing(no_lcd_flag) {
    ASSERT(static_cast<std::size_t>(lcd_mode) < FREE_TYPE_LIBRARY_COUNT);
    auto& slot = free_type_libraries()[static_cast<std::size_t>(lcd_mode)];
    library = slot.lock();
    if (library != nullptr) {
        return;
    }
    library = std::make_shared<FreeTypeLibrary>(lcd_mode);
    library->self = library;
    slot = library;
}

bool FreeTypeFont::load(JobState& job, File* file) {
    face.reset();
    if (library != nullptr) {
        face = library->load_face(job, file, pixel_size, antialiasing, no_lcd_smoothing);
    }
    return face != nullptr;
}
}
