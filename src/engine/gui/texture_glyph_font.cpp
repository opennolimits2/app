#include "engine/gui/texture_glyph_font.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/glyph_metrics.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_material_pass.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/gui/raster_font.hpp"
#include "engine/pixel_format.hpp"
#include "engine/texture_creation.hpp"
#include "engine/texture_load_options.hpp"
#include "engine/utf8_decoder.hpp"
#include "engine/vector.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <new>
#include <utility>
#include <vector>

namespace engine::gui {
namespace {
TextureGlyphEntry const* first_glyph_at_or_after(TextureGlyphFont const* font, std::uint32_t character) {
    return std::lower_bound(font->glyphs.data(), font->glyphs.data() + font->glyphs.size(), character,
                            [](TextureGlyphEntry const& entry, std::uint32_t value) { return entry.character < value; });
}

void remove_expired_fonts(std::vector<std::weak_ptr<TextureGlyphFont>>& fonts) {
    for (auto index = fonts.size(); index != 0; --index) {
        auto& font = fonts[index - 1];
        if (!font.expired()) {
            continue;
        }
        if (index != fonts.size()) {
            std::swap(font, fonts.back());
        }
        fonts.pop_back();
    }
}

}

TextureGlyphFont::TextureGlyphFont(std::shared_ptr<GuiMaterialPass> const& font_owner) : owner(font_owner) {}

TextureGlyphFont::~TextureGlyphFont() {
    if (owner != nullptr) {
        remove_expired_fonts(owner->font_cache);
    }
}

TextureGlyph* TextureGlyphFont::exact_glyph(std::uint32_t character) const {
    auto const* const end = glyphs.data() + glyphs.size();
    auto* const found = const_cast<TextureGlyphEntry*>(first_glyph_at_or_after(this, character));
    if (found == end || found->character != character) {
        return nullptr;
    }
    return &found->glyph;
}

TextureGlyph* TextureGlyphFont::find_glyph(std::uint32_t character) const {
    if (auto* const glyph = exact_glyph(character)) {
        return glyph;
    }
    return exact_glyph(0xfffdu);
}

float TextureGlyphFont::text_width(char const* text) const {
    Utf8Decoder decoder = {.cursor = text, .invalid = false};
    float total = 0.0f;
    while (auto const character = decoder.next()) {
        auto const* const glyph = find_glyph(character);
        if (glyph == nullptr) {
            continue;
        }
        total += (glyph->offset_x + glyph->width) + glyph->trailing_space;
    }
    if (std::isnan(total)) {
        return total;
    }
    return total > 0.0f ? total : 0.0f;
}

namespace {
constexpr TextureFlag plain_texture_flags = clamped_texture_flags | TextureFlag::no_compress | TextureFlag::no_resize;

constexpr std::uint32_t first_printable_character = 0x20;

constexpr std::uint32_t last_printable_character = 0x7e;

constexpr std::uint32_t replacement_character = 0xfffd;

constexpr std::int32_t glyph_padding = 1;

constexpr std::uint32_t smallest_atlas_width = 64;

struct RasterizedGlyph {
    std::uint32_t character = 0;
    std::int32_t left = 0;
    std::int32_t top = 0;
    std::int32_t width = 0;
    std::int32_t height = 0;
    float advance = 0.0f;
    std::vector<std::uint8_t> coverage;
    std::int32_t atlas_x = 0;
    std::int32_t atlas_y = 0;

    std::int32_t slot_width() const {
        return width + glyph_padding * 2;
    }

    std::int32_t slot_height() const {
        return height + glyph_padding * 2;
    }
};

RasterizedGlyph rasterize_glyph(RasterFont const& font, std::uint32_t character) {
    RasterizedGlyph glyph{.character = character};
    GlyphMetrics metrics{};
    font.reset_kerning();
    if (!font.glyph_metrics(character, &metrics) || metrics.pixel_width < 1 || metrics.pixel_height < 1) {
        return glyph;
    }
    glyph.advance = metrics.left_bearing + metrics.width + metrics.advance;
    auto const cell_width = metrics.pixel_width;
    auto const cell_height = metrics.pixel_height;
    std::vector<std::uint32_t> cell(static_cast<std::size_t>(cell_width) * static_cast<std::size_t>(cell_height), 0);
    font.begin_glyph();
    auto left = cell_width;
    auto right = -1;
    auto top = cell_height;
    auto bottom = -1;
    for (std::int32_t row = 0; row < cell_height; ++row) {
        for (std::int32_t column = 0; column < cell_width; ++column) {
            auto& pixel = cell[static_cast<std::size_t>(row) * static_cast<std::size_t>(cell_width) + static_cast<std::size_t>(column)];
            font.draw_glyph_pixel(column, row, &pixel, 0xffffffff, false);
            if ((pixel >> 24) == 0) {
                continue;
            }
            left = std::min(left, column);
            right = std::max(right, column);
            top = std::min(top, row);
            bottom = std::max(bottom, row);
        }
    }
    if (right < left || bottom < top) {
        return glyph;
    }
    glyph.left = left;
    glyph.top = top;
    glyph.width = right - left + 1;
    glyph.height = bottom - top + 1;
    glyph.coverage.reserve(static_cast<std::size_t>(glyph.width) * static_cast<std::size_t>(glyph.height));
    for (auto row = top; row <= bottom; ++row) {
        for (auto column = left; column <= right; ++column) {
            auto const pixel = cell[static_cast<std::size_t>(row) * static_cast<std::size_t>(cell_width) + static_cast<std::size_t>(column)];
            glyph.coverage.push_back(static_cast<std::uint8_t>(pixel >> 24));
        }
    }
    return glyph;
}

TextureGlyph texture_glyph(RasterizedGlyph const& rasterized, BitmapSize const& size, float line_height, float baseline_shift) {
    if (rasterized.coverage.empty()) {
        return {.character = rasterized.character, .trailing_space = rasterized.advance};
    }
    auto const offset_x = static_cast<float>(rasterized.left - glyph_padding);
    auto const offset_y = static_cast<float>(rasterized.top + glyph_padding) + baseline_shift;
    auto const width = static_cast<float>(rasterized.slot_width());
    auto const height = static_cast<float>(rasterized.slot_height());
    auto const bottom_up_y = size.height - (rasterized.atlas_y + rasterized.slot_height());
    Vector4<float> coordinates{};
    if (size.width >= 1 && size.height >= 1) {
        coordinates = {
            .x = static_cast<float>(rasterized.atlas_x) / static_cast<float>(size.width),
            .y = static_cast<float>(bottom_up_y + rasterized.slot_height()) / static_cast<float>(size.height),
            .z = static_cast<float>(rasterized.atlas_x + rasterized.slot_width()) / static_cast<float>(size.width),
            .w = static_cast<float>(bottom_up_y) / static_cast<float>(size.height),
        };
    }
    return {
        .character = rasterized.character,
        .height = height,
        .width = width,
        .offset_y = offset_y,
        .bottom = line_height - offset_y - height,
        .offset_x = offset_x,
        .trailing_space = rasterized.advance - offset_x - width,
        .texcoord_start = {.x = coordinates.x, .y = coordinates.y},
        .texcoord_end = {.x = coordinates.z, .y = coordinates.w},
    };
}

std::int32_t half_covered_rows(RasterizedGlyph const& glyph) {
    std::int32_t rows = 0;
    for (std::int32_t row = 0; row < glyph.height; ++row) {
        auto const first = glyph.coverage.begin() + static_cast<std::ptrdiff_t>(row) * glyph.width;
        if (*std::max_element(first, first + glyph.width) >= 0x80) {
            ++rows;
        }
    }
    return rows;
}

struct SizedFont {
    IntrusivePointer<Font> font;
    std::int32_t cap_height = 0;
    std::int32_t x_height = 0;
    float error = std::numeric_limits<float>::infinity();
};

SizedFont sized_font(FilePath const& font_path, std::int32_t pixel_size, float cap_height, float x_height) {
    auto font = GuiState::instance()->load_cached_font(font_path, std::max(pixel_size, 1), 1, 1);
    auto const* const raster = font != nullptr ? font->as_raster_font() : nullptr;
    if (raster == nullptr) {
        return {};
    }
    auto const measured_cap_height = half_covered_rows(rasterize_glyph(*raster, 'H'));
    auto const measured_x_height = half_covered_rows(rasterize_glyph(*raster, 'x'));
    return {
        .font = font,
        .cap_height = measured_cap_height,
        .x_height = measured_x_height,
        .error = std::fabs(static_cast<float>(measured_cap_height) - cap_height) + std::fabs(static_cast<float>(measured_x_height) - x_height),
    };
}

IntrusivePointer<Font> font_for_layout(FilePath const& font_path, float line_height, GlyphFontLayout const& layout) {
    auto const cap_height = line_height * layout.cap_height;
    auto const x_height = line_height * layout.x_height;
    auto const probe_pixel_size = std::max(static_cast<std::int32_t>(std::lround(line_height)), 1);
    auto const probe = sized_font(font_path, probe_pixel_size, cap_height, x_height);
    if (probe.font == nullptr || probe.cap_height < 1 || probe.x_height < 1) {
        return {};
    }
    auto const scale = (cap_height / static_cast<float>(probe.cap_height) + x_height / static_cast<float>(probe.x_height)) * 0.5f;
    auto const estimate = static_cast<std::int32_t>(std::lround(scale * static_cast<float>(probe_pixel_size)));
    auto best = sized_font(font_path, estimate, cap_height, x_height);
    for (auto const candidate : {estimate - 1, estimate + 1}) {
        auto sized = sized_font(font_path, candidate, cap_height, x_height);
        if (sized.error < best.error) {
            best = std::move(sized);
        }
    }
    return best.font;
}
}

bool TextureGlyphFont::load(FilePath const& font_path, float requested_line_height, GlyphFontLayout const& requested_layout) {
    texture.reset();
    path.clear();
    glyphs.clear();
    line_height = 0.0f;
    auto const font = font_for_layout(font_path, requested_line_height, requested_layout);
    auto const* const raster = font != nullptr ? font->as_raster_font() : nullptr;
    if (raster == nullptr) {
        return false;
    }
    path.assign(font_path);
    line_height = requested_line_height;
    layout = requested_layout;
    auto const baseline_shift = std::round(line_height * layout.baseline) - raster->ascent();
    std::vector<RasterizedGlyph> rasterized;
    for (auto character = first_printable_character; character <= last_printable_character; ++character) {
        rasterized.push_back(rasterize_glyph(*raster, character));
    }
    rasterized.push_back(rasterize_glyph(*raster, replacement_character));
    std::int64_t area = 0;
    std::int32_t widest = 0;
    for (auto const& glyph : rasterized) {
        area += static_cast<std::int64_t>(glyph.slot_width()) * glyph.slot_height();
        widest = std::max(widest, glyph.slot_width());
    }
    auto const square_side = static_cast<std::uint32_t>(std::ceil(std::sqrt(static_cast<double>(area))));
    auto const atlas_width = static_cast<std::int32_t>(std::bit_ceil(std::max({square_side, static_cast<std::uint32_t>(widest), smallest_atlas_width})));
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t shelf_height = 0;
    for (auto& glyph : rasterized) {
        if (x + glyph.slot_width() > atlas_width) {
            x = 0;
            y += shelf_height;
            shelf_height = 0;
        }
        glyph.atlas_x = x;
        glyph.atlas_y = y;
        x += glyph.slot_width();
        shelf_height = std::max(shelf_height, glyph.slot_height());
    }
    auto const used_height = static_cast<std::uint32_t>(y + shelf_height);
    BitmapSize const size = {.width = atlas_width, .height = static_cast<std::int32_t>(std::bit_ceil(std::max(used_height, std::uint32_t{1})))};
    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(size.width) * static_cast<std::size_t>(size.height), 0);
    for (auto const& glyph : rasterized) {
        for (std::int32_t row = 0; row < glyph.height; ++row) {
            auto const atlas_row = size.height - 1 - (glyph.atlas_y + glyph_padding + row);
            for (std::int32_t column = 0; column < glyph.width; ++column) {
                std::uint32_t const coverage =
                    glyph.coverage[static_cast<std::size_t>(row) * static_cast<std::size_t>(glyph.width) + static_cast<std::size_t>(column)];
                auto const atlas_column = glyph.atlas_x + glyph_padding + column;
                pixels[static_cast<std::size_t>(atlas_row) * static_cast<std::size_t>(size.width) + static_cast<std::size_t>(atlas_column)] =
                    coverage | coverage << 8 | coverage << 16 | coverage << 24;
            }
        }
    }
    auto const flags = plain_texture_flags;
    texture = create_bitmap_texture(&size, luma_format(), &flags, PixelFormat::rgba8, pixels.data(), size.width);
    if (texture == nullptr) {
        return false;
    }
    for (auto const& glyph : rasterized) {
        auto const texture_glyph_entry = texture_glyph(glyph, size, line_height, baseline_shift);
        glyphs.push_back({.character = texture_glyph_entry.character, .glyph = texture_glyph_entry});
    }
    return !glyphs.empty();
}
}
