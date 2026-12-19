#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/font_lcd_mode.hpp"
#include "engine/ref_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/gui/glyph_metrics.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <freetype/freetype.h>
#include <memory>
#include <string>
#include <type_traits>

namespace engine {
struct Bitmap;
struct File;
struct JobState;
}

namespace engine::gui {
struct FreeTypeLibrary;
struct RasterFont;

struct GlyphCacheEntry {
    GlyphMetrics metrics;
    std::int32_t character = 0;
    std::uint32_t glyph_index = 0;
    std::int32_t age = 0;
};

constexpr std::size_t GLYPH_CACHE_SIZE = 80;
}
