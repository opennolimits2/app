#include "engine/gui/window_shadow.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/color.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_views.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace engine::gui {

namespace {

constexpr std::uint32_t COVERED_ALPHA_MASK = 0xff000000;

}

void WindowShadow::store(Bitmap* target, std::int32_t column, std::int32_t row, std::uint32_t color) {
    target->pixels[static_cast<std::int64_t>(target->size.width) *static_cast<std::int64_t>(row) + static_cast<std::int64_t>(column)] = color;
}

WindowShadow::WindowShadow(char const* class_name, std::int32_t shadow_radius, std::int32_t shadow_offset_x, std::int32_t shadow_offset_y)
    : skin_class_name(class_name), radius(shadow_radius), offset_x(shadow_offset_x), offset_y(shadow_offset_y) {
    auto const frame_size = static_cast<std::int32_t>((static_cast<std::uint32_t>(shadow_radius) << 1) | 1u);
    insets = {.top = frame_size, .left = frame_size, .bottom = frame_size, .right = frame_size};
    bitmap = engine::create_bitmap();
    auto const bitmap_size = static_cast<std::int32_t>((static_cast<std::uint32_t>(frame_size) << 1) | 1u);
    bitmap->set_size({.width = bitmap_size, .height = bitmap_size});
    bitmap->fill(0xff0000ffu);
    falloff_scale = radius != 0 ? 1.0f / (static_cast<float>(radius) * 1.41421354f) : 0.0f;
}

std::uint32_t WindowShadow::shadow_color(Graphics const* graphics, std::int32_t width, std::int32_t height, std::int32_t x, std::int32_t y) const {
    PackedColor color{.channels = 0};
    auto const reach = radius;
    if (reach < 0) {
        return 0;
    }
    auto const sample_left = x - offset_x;
    auto const sample_top = y - offset_y;
    auto covered = 0.0f;
    auto total = 0.0f;
    for (auto row = -reach;; ++row) {
        auto const row_squared = row * row;
        auto const sample_y = sample_top + row;
        if (sample_y < height && sample_y >= 0) {
            for (auto column = -reach; column <= reach; ++column) {
                auto inside = false;
                auto const sample_x = sample_left + column;
                if (sample_x >= 0 && sample_x < width) {
                    inside = (graphics->pixel_at(sample_x, sample_y) & COVERED_ALPHA_MASK) != 0;
                }
                auto const weight = 1.0f - std::sqrt(static_cast<float>(column * column + row_squared)) * falloff_scale;
                covered += inside ? weight : -0.0f;
                total += weight;
            }
        } else {
            auto const scale = falloff_scale;
            for (auto column = -reach; column <= reach; ++column) {
                total += 1.0f - std::sqrt(static_cast<float>(column * column + row_squared)) * scale;
            }
        }
        if (row == reach) {
            break;
        }
    }
    if (total <= 0x1p-22f) {
        return 0;
    }
    auto const ratio = covered / total;
    auto const limited = ratio > 0.0f ? std::fmin(ratio, 1.0f) : 0.0f;
    auto alpha = static_cast<std::int32_t>(std::pow(limited, 1.4f) * 255.0f);
    alpha = alpha < 0xff ? alpha : 0xff;
    alpha = alpha > 0 ? alpha : 0;
    color.set_alpha(static_cast<std::uint8_t>(alpha));
    return color.channels;
}

void WindowShadow::render(Graphics const* graphics, std::int32_t width, std::int32_t height) {
    auto* target = bitmap.get();
    if (target == nullptr) {
        return;
    }
    auto const top = insets.top;
    auto const left = insets.left;
    auto const bottom = insets.bottom;
    auto const right = insets.right;
    auto const bitmap_width = target->size.width;
    auto const bitmap_height = target->size.height;
    if (top >= 1) {
        if (left >= 1) {
            for (std::int32_t row = 0; row < top; ++row) {
                for (std::int32_t column = 0; column < left; ++column) {
                    store(target, column, bitmap_height - 1 - row, shadow_color(graphics, width, height, column, row));
                }
            }
        }
        if (right >= 1) {
            for (std::int32_t row = 0; row < top; ++row) {
                for (std::int32_t column = 0; column < right; ++column) {
                    store(target, bitmap_width - right + column, bitmap_height - 1 - row, shadow_color(graphics, width, height, width + column - right, row));
                }
            }
        }
    }
    if (bottom >= 1) {
        if (left >= 1) {
            for (std::int32_t row = 0; row < bottom; ++row) {
                for (std::int32_t column = 0; column < left; ++column) {
                    store(target, column, bottom - 1 - row, shadow_color(graphics, width, height, column, row + height - bottom));
                }
            }
        }
        if (right >= 1) {
            for (std::int32_t row = 0; row < bottom; ++row) {
                for (std::int32_t column = 0; column < right; ++column) {
                    store(target, bitmap_width - right + column, bottom - 1 - row,
                          shadow_color(graphics, width, height, width + column - right, row + height - bottom));
                }
            }
        }
    }
    if (top >= 1) {
        for (std::int32_t row = 0; row < top; ++row) {
            store(target, left, bitmap_height - 1 - row, shadow_color(graphics, width, height, left, row));
        }
    }
    if (bottom >= 1) {
        for (std::int32_t row = 0; row < bottom; ++row) {
            store(target, left, row, shadow_color(graphics, width, height, left, height - 1 - row));
        }
    }
    if (left >= 1) {
        for (std::int32_t column = 0; column < left; ++column) {
            store(target, column, bitmap_height - 1 - top, shadow_color(graphics, width, height, column, top));
        }
    }
    if (right >= 1) {
        for (std::int32_t step = 1; step <= right; ++step) {
            store(target, bitmap_width - step, bitmap_height - 1 - top, shadow_color(graphics, width, height, width - step, top));
        }
    }
    rendered = true;
}

void WindowShadow::clear_frame(Graphics* graphics, std::int32_t width, std::int32_t height) const {
    auto const bottom = insets.bottom;
    auto const right = insets.right;
    auto const top = insets.top;
    auto const left = insets.left;
    auto const saved_mode = graphics->set_blend_mode(BlendMode::copy);
    auto const saved_gradient = graphics->gradient_enabled;
    graphics->gradient_enabled = false;
    auto const saved_color = graphics->current_color();
    graphics->set_color(0x00000000u);
    Rect const above = {.x = 0, .y = 0, .width = width, .height = top};
    graphics->fill_rect(&above);
    auto const side_height = std::max(height - (top + bottom), 0);
    Rect const left_side = {.x = 0, .y = top, .width = left, .height = side_height};
    graphics->fill_rect(&left_side);
    Rect const right_side = {.x = width - right, .y = top, .width = right, .height = side_height};
    graphics->fill_rect(&right_side);
    graphics->set_color(0x000000ffu);
    Rect const below = {.x = 0, .y = height - bottom, .width = width, .height = bottom};
    graphics->fill_rect(&below);
    graphics->gradient_enabled = saved_gradient;
    graphics->set_blend_mode(saved_mode);
    graphics->set_color(saved_color);
}

void WindowShadow::draw_frame(Graphics* graphics, std::int32_t width, std::int32_t height) const {
    auto const* source = bitmap.get();
    if (source == nullptr) {
        return;
    }
    auto const top = insets.top;
    auto const left = insets.left;
    auto const bottom = insets.bottom;
    auto const right = insets.right;
    auto const bitmap_width = source->size.width;
    auto const bitmap_height = source->size.height;
    auto const saved_mode = graphics->set_blend_mode(BlendMode::copy);
    graphics->draw_bitmap_region(0, 0, source, 0, 0, left, top);
    auto const right_x = width - right;
    auto const right_source_x = bitmap_width - right;
    graphics->draw_bitmap_region(right_x, 0, source, right_source_x, 0, right, top);
    auto const bottom_y = height - bottom;
    graphics->draw_bitmap_region(0, bottom_y, source, 0, top + 1, left, bottom);
    auto const bottom_source_y = bitmap_height - bottom;
    graphics->draw_bitmap_region(right_x, bottom_y, source, right_source_x, bottom_source_y, right, bottom);
    auto const middle_width = width - (left + right);
    graphics->draw_bitmap_scaled(left, 0, middle_width, top, false, false, source, left, 0, 1, top);
    graphics->draw_bitmap_scaled(left, bottom_y, std::max(middle_width, 0), bottom, false, false, source, left, bottom_source_y, 1, bottom);
    auto const middle_height = height - (top + bottom);
    graphics->draw_bitmap_scaled(0, top, left, middle_height, false, false, source, 0, top, left, 1);
    graphics->draw_bitmap_scaled(right_x, top, right, std::max(middle_height, 0), false, false, source, right_source_x, top, right, 1);
    graphics->set_blend_mode(saved_mode);
}

}
