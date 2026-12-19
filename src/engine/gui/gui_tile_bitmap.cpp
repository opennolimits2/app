#include "engine/allege.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/gui/gui_window_draw.hpp"
#include "engine/gui/window_focus_state.hpp"
#include "engine/partial_texture.hpp"
#include "engine/renderer.hpp"
#include "engine/texture.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <ranges>
#include <utility>
#include <vector>

namespace engine {

CountedPartialTexture create_partial_texture(std::int32_t width, std::int32_t height, std::uint8_t filter, TextureFlag const* flags) {
    auto creation_flags = *flags;
    return gui::GuiState::instance()->acquire_partial_texture(nullptr, 0, width, height, filter, &creation_flags);
}

}

namespace engine::gui {

namespace {

constexpr std::uint64_t MINIMUM_POOLED_TEXTURES = 10;

std::int32_t without_border(bool bordered, std::int32_t size) {
    return bordered ? size - 2 : size;
}

}

bool gui_textures_swap_red_and_blue() {
    return false;
}

void release_partial_texture_later(CountedPartialTexture& texture) {
    auto* const state = GuiState::instance();
    if (state == nullptr || texture == nullptr) {
        return;
    }
    state->released_textures.push_back(std::move(texture));
}

void trim_released_textures(bool release_all) {
    auto& released = GuiState::instance()->released_textures;
    if (release_all) {
        released.clear();
        return;
    }
    auto count = static_cast<std::uint64_t>(released.size());
    auto const live_textures = std::atomic_ref{partial_texture_count}.load(std::memory_order_acquire);
    auto const excess = static_cast<std::uint64_t>(static_cast<std::int64_t>(live_textures) - static_cast<std::int64_t>(count));
    auto const kept = std::max(excess / 3, MINIMUM_POOLED_TEXTURES);
    while (count > kept) {
        auto const scanned = std::max<std::uint64_t>(count, 1);
        --count;
        auto& pool = GuiState::instance()->released_textures;
        std::uint64_t smallest_area = 0;
        std::uint64_t smallest_index = 0;
        for (std::uint64_t index = 0; index != scanned; ++index) {
            auto const& size = pool[index]->texture->size;
            auto const area = static_cast<std::uint64_t>(static_cast<std::int64_t>(size.height) * size.width);
            if (index == 0 || area < smallest_area) {
                smallest_index = index;
                smallest_area = area;
            }
        }
        if (smallest_index < count) {
            pool[smallest_index] = std::move(pool.back());
        }
        pool.pop_back();
    }
}

void WindowFocusState::update(std::uint32_t const* pixels, std::int32_t x, std::int32_t y, std::int32_t update_width, std::int32_t update_height) {
    if (textures_released) {
        return;
    }
    std::int32_t const border = bordered ? 1 : 0;
    auto const swap = gui_textures_swap_red_and_blue();
    if (row_heights.empty() || column_widths.empty()) {
        return;
    }
    auto const column_count = column_widths.size();
    auto const row_count = row_heights.size();
    auto const bottom = update_height + y;
    auto const right = update_width + x;
    auto const columns = std::max<std::size_t>(column_count, 1);
    auto const rows = std::max<std::size_t>(row_count, 1);
    auto tile_y = -border;
    for (std::size_t row = 0; row != rows; ++row) {
        auto const tile_height = row_heights[row];
        auto const inner_bottom = row + 1 == row_count ? height - tile_y : tile_height - 1;
        if (bottom > tile_y && tile_height + tile_y > y) {
            auto const vertical = upload_area(y, bottom, tile_y, tile_height + tile_y);
            if (vertical.count >= 1) {
                auto const last_row = vertical.end - 1;
                std::int32_t tile_x = bordered ? -1 : 0;
                for (std::size_t column = 0; column != columns; ++column) {
                    auto const tile_width = column_widths[column];
                    auto const inner_right = column + 1 == column_count ? width - tile_x : tile_width - 1;
                    if (right > tile_x && tile_width + tile_x > x) {
                        auto const horizontal = upload_area(x, right, tile_x, tile_width + tile_x);
                        if (horizontal.count >= 1) {
                            auto* const texture = textures[row * column_widths.size() + column].get();
                            auto const source = [&](std::int32_t source_x, std::int32_t source_y) { return pixels + width * source_y + source_x; };
                            texture->update_from_memory(source(horizontal.source, vertical.source), width, horizontal.offset, vertical.offset,
                                                        horizontal.count, vertical.count, swap);
                            if (bordered) {
                                auto right_edge = false;
                                if (horizontal.offset == 1) {
                                    texture->update_from_memory(source(horizontal.source, vertical.source), width, 0, vertical.offset, 1, vertical.count,
                                                                swap);
                                    if (vertical.offset == 1) {
                                        texture->update_from_memory(source(horizontal.source, vertical.source), width, 0, 0, 1, 1, swap);
                                    }
                                }
                                if (horizontal.count + horizontal.offset == inner_right) {
                                    right_edge = true;
                                    texture->update_from_memory(source(horizontal.end - 1, vertical.source), width, inner_right, vertical.offset, 1,
                                                                vertical.count, swap);
                                    if (vertical.offset == 1) {
                                        texture->update_from_memory(source(horizontal.end - 1, vertical.source), width, inner_right, 0, 1, 1, swap);
                                    }
                                }
                                if (vertical.offset == 1) {
                                    texture->update_from_memory(source(horizontal.source, vertical.source), width, horizontal.offset, 0, horizontal.count, 1,
                                                                swap);
                                }
                                if (vertical.count + vertical.offset == inner_bottom) {
                                    texture->update_from_memory(source(horizontal.source, last_row), width, horizontal.offset, inner_bottom,
                                                                horizontal.count, 1, swap);
                                    if (horizontal.offset == 1) {
                                        texture->update_from_memory(source(horizontal.source, last_row), width, 0, inner_bottom, 1, 1, swap);
                                    }
                                    if (right_edge) {
                                        texture->update_from_memory(source(horizontal.end - 1, last_row), width, inner_right, inner_bottom, 1, 1, swap);
                                    }
                                }
                            }
                        }
                    }
                    tile_x += without_border(bordered, tile_width);
                }
            }
        }
        tile_y += without_border(bordered, tile_height);
    }
}

void GuiRenderer::draw_tile_bitmap(WindowFocusState* bitmap, Vector3<float> const* position, bool linear_filtering, std::uint8_t alpha, float zoom) {
    if (bitmap == nullptr || alpha == 0) {
        return;
    }
    ASSERT(context != nullptr);
    auto const bordered = bitmap->bordered;
    set_draw_mode(linear_filtering ? DrawMode::blended : DrawMode::opaque, alpha, nullptr);
    if (bitmap->row_heights.empty() || bitmap->column_widths.empty()) {
        return;
    }
    auto const full_width = bitmap->width;
    auto remaining_height = bitmap->height;
    auto const columns = std::max<std::size_t>(bitmap->column_widths.size(), 1);
    auto const rows = std::max<std::size_t>(bitmap->row_heights.size(), 1);
    std::int32_t y = 0;
    for (std::size_t row = 0; row != rows; ++row) {
        auto const tile_height = bitmap->row_heights[row];
        auto const visible_height = std::min(without_border(bordered, tile_height), remaining_height);
        auto const tile_height_float = static_cast<float>(tile_height);
        auto v_start = 0.0f;
        auto v_end_pixels = visible_height;
        if (bordered) {
            v_end_pixels = visible_height + 1;
            v_start = 1.0f / tile_height_float;
        }
        auto const v_end = static_cast<float>(v_end_pixels) / tile_height_float;
        auto const next_y = visible_height + y;
        auto const position_y = position->y;
        auto const top = (static_cast<float>(y) * zoom + position_y) * scale.y;
        auto const bottom = (static_cast<float>(next_y) * zoom + position_y) * scale.y;
        auto remaining_width = full_width;
        std::int32_t x = 0;
        for (std::size_t column = 0; column != columns; ++column) {
            auto const tile_width = bitmap->column_widths[column];
            auto const visible_width = std::min(without_border(bordered, tile_width), remaining_width);
            auto const tile_width_float = static_cast<float>(tile_width);
            auto u_start = 0.0f;
            auto u_end_pixels = visible_width;
            if (bordered) {
                u_end_pixels = visible_width + 1;
                u_start = 1.0f / tile_width_float;
            }
            auto* const texture = bitmap->textures[row * bitmap->column_widths.size() + column].get();
            texture->flush(context);
            std::shared_ptr<Texture> const texture_reference = texture->texture;
            set_global_texture(GLOBAL_TEXTURE_SLOT, texture_reference);
            auto const u_end = static_cast<float>(u_end_pixels) / tile_width_float;
            auto const next_x = visible_width + x;
            auto const position_x = position->x;
            auto const left = (static_cast<float>(x) * zoom + position_x) * scale.x;
            auto const right = (static_cast<float>(next_x) * zoom + position_x) * scale.x;
            GuiQuad const quad = {.depth = position->z,
                                  .left = left,
                                  .top = top,
                                  .right = right,
                                  .bottom = bottom,
                                  .texture_coordinates = {u_start, v_start, u_start, v_end, u_end, v_end, u_end, v_start}};
            if (auto* const target = dynamic_draw; target != nullptr) {
                target->begin_primitives(DynamicPrimitiveType::quads);
                emit_quad(target, &quad);
                target->end_primitives();
            }
            remaining_width -= visible_width;
            x = next_x;
        }
        remaining_height -= visible_height;
        y = next_y;
    }
}

}
