#include "engine/gui/window_focus_state.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/localization.hpp"
#include "engine/partial_texture.hpp"
#include "engine/renderer.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <string>
#include <vector>

namespace engine::gui {
namespace {
constexpr std::int32_t LARGEST_TILE_TEXTURE = 0x100;

constexpr std::int32_t PREFERRED_TILE_TEXTURE = 0x40;

constexpr std::int32_t SMALLEST_BORDERED_TEXTURE = 3;

constexpr TextureFlag bordered_texture_flags = clamped_texture_flags;

constexpr TextureFlag plain_texture_flags = clamped_texture_flags | TextureFlag::point_filter;
}

WindowFocusState::UploadArea WindowFocusState::upload_area(std::int32_t start, std::int32_t limit, std::int32_t tile_start, std::int32_t tile_end) {
    auto const delta = start - tile_start;
    auto const source = delta < 0 ? tile_start : start;
    auto const end = limit < tile_end ? limit : tile_end;
    return {.source = source, .offset = delta > 0 ? delta : 0, .end = end, .count = end - source};
}

void WindowFocusState::compute_tile_sizes(std::int32_t preferred_size, std::int32_t maximum_size, std::int32_t length, bool with_border,
                                          std::vector<std::int32_t>* sizes) {
    sizes->clear();
    if (with_border) {
        ASSERT(maximum_size >= SMALLEST_BORDERED_TEXTURE);
    } else {
        ASSERT(maximum_size >= 1);
    }
    auto remaining = length;
    while (remaining > 0) {
        auto const needed = static_cast<std::uint32_t>(with_border ? remaining + 2 : remaining);
        auto const power = static_cast<std::int32_t>(std::bit_floor(needed));
        auto const preferred = power > preferred_size ? power : preferred_size;
        auto size = preferred < maximum_size ? preferred : maximum_size;
        sizes->push_back(size);
        if (with_border) {
            size -= 2;
            ASSERT(size > 0);
        }
        remaining -= size < remaining ? size : remaining;
    }
    while (sizes->size() > 1) {
        auto const last = sizes->back();
        auto& previous = (*sizes)[sizes->size() - 2];
        if (last != previous || last * 2 > maximum_size) {
            return;
        }
        previous = last * 2;
        sizes->pop_back();
    }
}

void WindowFocusState::clear() {
    for (auto& slot : textures) {
        if (slot == nullptr) {
            continue;
        }
        release_partial_texture_later(slot);
        slot.reset();
    }
    textures.clear();
    column_widths.clear();
    row_heights.clear();
    width = 0;
    height = 0;
    textures_released = false;
    bordered = false;
    texture_flags = {};
}

void WindowFocusState::rebuild(std::uint32_t const* pixels, std::int32_t new_width, std::int32_t new_height, bool linear_filtering, bool with_border) {
    std::int32_t maximum_texture_size = 0;
    Renderer::instance()->get_integer(RendererInteger::maximum_texture_size, &maximum_texture_size);
    if (maximum_texture_size > LARGEST_TILE_TEXTURE) {
        maximum_texture_size = LARGEST_TILE_TEXTURE;
    } else {
        ASSERT(!with_border || maximum_texture_size >= SMALLEST_BORDERED_TEXTURE);
    }
    auto const preferred_size = maximum_texture_size < PREFERRED_TILE_TEXTURE ? maximum_texture_size : PREFERRED_TILE_TEXTURE;
    clear();
    width = new_width;
    height = new_height;
    bordered = with_border;
    compute_tile_sizes(preferred_size, maximum_texture_size, new_width, with_border, &column_widths);
    compute_tile_sizes(preferred_size, maximum_texture_size, new_height, with_border, &row_heights);
    auto const count = row_heights.size() * column_widths.size();
    auto const size = textures.size();
    if (count != size) {
        textures.resize(count);
    }
    texture_flags = with_border ? bordered_texture_flags : plain_texture_flags;
    texture_filter = linear_filtering ? 10 : 9;
    if (!row_heights.empty() && !column_widths.empty()) {
        auto const columns = std::max<std::size_t>(column_widths.size(), 1);
        auto const rows = std::max<std::size_t>(row_heights.size(), 1);
        for (std::size_t row = 0; row != rows; ++row) {
            auto const tile_height = row_heights[row];
            for (std::size_t column = 0; column != columns; ++column) {
                auto const flags = texture_flags;
                textures[row * column_widths.size() + column] = create_partial_texture(column_widths[column], tile_height, texture_filter, &flags);
            }
        }
    }
    trim_released_textures(false);
    if (pixels != nullptr) {
        update(pixels, 0, 0, new_width, new_height);
    }
}

WindowFocusState::~WindowFocusState() {
    clear();
    trim_released_textures(false);
}

void WindowFocusState::release_textures() {
    if (textures_released) {
        return;
    }
    for (auto& slot : textures) {
        if (slot == nullptr) {
            continue;
        }
        release_partial_texture_later(slot);
        slot.reset();
    }
    textures_released = true;
}

void WindowFocusState::restore_textures() {
    if (!textures_released) {
        return;
    }
    if (row_heights.size() != 0 && column_widths.size() != 0) {
        for (std::size_t row = 0; row < std::max<std::size_t>(row_heights.size(), 1); ++row) {
            auto const height = row_heights[row];
            for (std::size_t column = 0; column < std::max<std::size_t>(column_widths.size(), 1); ++column) {
                auto value = texture_flags;
                textures[row * column_widths.size() + column] = create_partial_texture(column_widths[column], height, texture_filter, &value);
            }
        }
    }
    textures_released = false;
}
}
