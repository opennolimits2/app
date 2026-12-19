#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::gui {
struct Font;

enum class FontFamily {
    sans,
    monospaced,
    serif,
};

FilePath bundled_font_path(FontFamily family, bool bold, bool italic);
IntrusivePointer<Font> find_font(std::int32_t font_id, float size, bool uses_font_scale, bool uses_default_style, bool bold, bool italic);

struct FontCacheEntry {
    IntrusivePointer<Font> font;
    FilePath path;
    std::int32_t pixel_size = 0;
    bool font_smoothing = false;
    bool antialiasing = false;
    bool no_lcd_smoothing = false;

    FontCacheEntry() = default;
    FontCacheEntry(FontCacheEntry const& other);
    FontCacheEntry(FontCacheEntry&& other) noexcept;
    FontCacheEntry& operator=(FontCacheEntry&& other) noexcept;
    ~FontCacheEntry();

    bool matches(FilePath const& requested_path, std::int32_t requested_pixel_size, bool requested_antialiasing,
                 bool requested_no_lcd_smoothing, bool requested_font_smoothing) const;
};

using FontCache = std::vector<FontCacheEntry>;

IntrusivePointer<Font> cached_font(FontCache& cache, FilePath const& path, std::int32_t pixel_size, bool antialiasing, bool no_lcd_smoothing,
                               bool font_smoothing);
}
