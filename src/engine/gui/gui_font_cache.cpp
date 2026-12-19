#include "engine/gui/gui_font_cache.hpp"

#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/free_type_font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/gui/raster_font.hpp"
#include "engine/job_state.hpp"
#include "engine/string_tools.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace engine::gui {

namespace {

constexpr std::size_t CACHE_CAPACITY = 100;
constexpr std::int32_t monospaced_font_identifier = 0;
constexpr std::int32_t serif_font_identifier = 1;
constexpr std::int32_t last_font_identifier = 4;
constexpr float regular_font_scale = 13.0f;
constexpr float monospaced_font_scale = 12.0f;

constexpr std::array<std::array<char const*, 4>, 3> bundled_font_files = {{
    {"base:data/fonts/DejaVuSans.ttf", "base:data/fonts/DejaVuSans-Bold.ttf", "base:data/fonts/DejaVuSans.ttf",
     "base:data/fonts/DejaVuSans-Bold.ttf"},
    {"base:data/fonts/DejaVuSansMono.ttf", "base:data/fonts/DejaVuSansMono-Bold.ttf", "base:data/fonts/DejaVuSansMono.ttf",
     "base:data/fonts/DejaVuSansMono-Bold.ttf"},
    {"base:data/fonts/DejaVuSans.ttf", "base:data/fonts/DejaVuSans-Bold.ttf", "base:data/fonts/DejaVuSans.ttf",
     "base:data/fonts/DejaVuSans-Bold.ttf"},
}};

}

FontCacheEntry::FontCacheEntry(FontCacheEntry const& other) = default;

bool FontCacheEntry::matches(FilePath const& requested_path, std::int32_t requested_pixel_size, bool requested_antialiasing,
                             bool requested_no_lcd_smoothing, bool requested_font_smoothing) const {
    return path.text == requested_path.text && font_smoothing == requested_font_smoothing && pixel_size == requested_pixel_size &&
           antialiasing == requested_antialiasing && no_lcd_smoothing == requested_no_lcd_smoothing;
}

FontCacheEntry::FontCacheEntry(FontCacheEntry&& other) noexcept = default;

FontCacheEntry& FontCacheEntry::operator=(FontCacheEntry&& other) noexcept = default;

FontCacheEntry::~FontCacheEntry() = default;

IntrusivePointer<Font> cached_font(FontCache& cache, FilePath const& path, std::int32_t pixel_size, bool antialiasing, bool no_lcd_smoothing,
                               bool font_smoothing) {
    for (std::size_t index = 0; index < cache.size(); ++index) {
        if (!cache[index].matches(path, pixel_size, antialiasing, no_lcd_smoothing, font_smoothing)) {
            continue;
        }
        auto result = cache[index].font;
        if (index + 1 == cache.size()) {
            return result;
        }
        auto recent = cache[index];
        cache.erase(cache.begin());
        cache.push_back(std::move(recent));
        return result;
    }
    JobState job;
    auto file = open_file(path);
    if (file == nullptr) {
        job.add_file_failure(path, false);
        return {};
    }
    auto extension = path.extension();
    to_lower(extension);
    RasterFont* font = nullptr;
    if (extension == ".ttf") {
        font = new FreeTypeFont(font_smoothing ? FontLcdMode::horizontal_rgb : FontLcdMode::none, pixel_size, antialiasing, no_lcd_smoothing);
    }
    IntrusivePointer<Font> owned_font(font);
    if (font != nullptr && font->load(job, file.get())) {
        if (cache.size() == CACHE_CAPACITY) {
            cache.erase(cache.begin());
        }
        FontCacheEntry entry;
        entry.font = owned_font;
        entry.path = path;
        entry.pixel_size = pixel_size;
        entry.font_smoothing = font_smoothing;
        entry.antialiasing = antialiasing;
        entry.no_lcd_smoothing = no_lcd_smoothing;
        cache.push_back(std::move(entry));
        return owned_font;
    }
    job.add_file_failure(path, false);
    return {};
}

FilePath bundled_font_path(FontFamily family, bool bold, bool italic) {
    auto const style = (bold ? 1u : 0u) | (italic ? 2u : 0u);
    return FilePath(bundled_font_files[static_cast<std::size_t>(family)][style]);
}

IntrusivePointer<Font> find_font(std::int32_t font_id, float size, bool uses_font_scale, bool uses_default_style, bool bold, bool italic) {
    if (font_id < 0 || font_id > last_font_identifier) {
        return {};
    }
    auto family = FontFamily::sans;
    if (font_id == monospaced_font_identifier) {
        family = FontFamily::monospaced;
    } else if (font_id == serif_font_identifier) {
        family = FontFamily::serif;
    }
    auto const font_scale = family == FontFamily::monospaced ? monospaced_font_scale : regular_font_scale;
    auto const scaled = std::fmax(scale_factor() * size * (uses_font_scale ? font_scale : 1.0f), 1.0f);
    auto const pixel_size = static_cast<std::int32_t>(std::lround(scaled));
    return GuiState::instance()->load_cached_font(bundled_font_path(family, !uses_default_style && bold, !uses_default_style && italic), pixel_size, 1, 0);
}

}
