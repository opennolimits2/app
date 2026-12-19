#include "engine/gui/gui_graphics.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/gui/aligned_pixels_deleter.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/glyph_metrics.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_color_dialog.hpp"
#include "engine/gui/gui_combo_box_view.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window_draw.hpp"
#include "engine/gui/label_view.hpp"
#include "engine/gui/raster_font.hpp"
#include "engine/gui/row_span.hpp"
#include "engine/intersection.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "engine/wide_text.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <vector>

namespace engine::gui {
void Graphics::invert_pixel(std::int32_t x, std::int32_t y) {
    auto const pixel = pixel_at(x, y);
    PackedColor inverted = {.channels = ~pixel};
    inverted.set_alpha(static_cast<std::uint8_t>(pixel >> 24));
    set_pixel_color(x, y, inverted.channels);
}

void Graphics::invert_frame(std::int32_t x, std::int32_t y, std::int32_t frame_width, std::int32_t frame_height) {
    if (frame_width >= 1) {
        auto const bottom = (frame_height - 1) + y;
        auto column = x;
        for (auto remaining = frame_width; remaining != 0; --remaining) {
            invert_pixel(column, y);
            invert_pixel(column, bottom);
            ++column;
        }
    }
    if (frame_height >= 3) {
        auto const right = (x + frame_width) - 1;
        auto row = y + 1;
        for (auto remaining = frame_height - 2; remaining != 0; --remaining) {
            invert_pixel(x, row);
            invert_pixel(right, row);
            ++row;
        }
    }
}

namespace {
std::int32_t rounded_half_away(float value) {
    auto const bias = !(value >= 0.0f) ? -0.49999988f : 0.5f;
    return static_cast<std::int32_t>(value + bias);
}

std::uint32_t swapped(std::uint32_t value) {
    PackedColor packed{.channels = value};
    return packed.swapped_red_and_blue();
}
}

Point Graphics::translation() const {
    if (translation_stack.empty()) {
        return origin;
    }
    return {.x = origin.x - translation_stack.front().x, .y = origin.y - translation_stack.front().y};
}

std::uint32_t Graphics::adjusted_color(std::uint32_t requested) const {
    if (saturation == 0xff) {
        return requested;
    }
    PackedColor const packed{.channels = requested};
    auto const gray = packed.luminance(LuminanceMode::rec601_linear);
    auto value = static_cast<std::uint64_t>(gray) << 16;
    value = (value & ~std::uint64_t{0xff000000}) | (static_cast<std::uint64_t>(requested >> 24) << 24);
    value = (value & ~std::uint64_t{0xff00}) | (static_cast<std::uint64_t>(gray & 0xff) << 8);
    value |= gray;
    auto const desaturated = static_cast<std::uint32_t>(value);
    if (saturation == 0) {
        return desaturated;
    }
    PackedColor mixed;
    mixed.set_interpolated(desaturated, requested, static_cast<float>(saturation) / 255.0f, true);
    return mixed.channels;
}

std::uint32_t Graphics::gradient_color(std::int32_t x, std::int32_t y) const {
    return (this->*gradient)(x, y);
}

void Graphics::push_translation(Point const* offset) {
    translation_stack.push_back(*offset);
    origin = {.x = origin.x + offset->x, .y = origin.y + offset->y};
}

void Graphics::pop_translation() {
    auto const& top = translation_stack.back();
    origin = {.x = origin.x - top.x, .y = origin.y - top.y};
    translation_stack.pop_back();
}

void Graphics::set_saturation(std::uint8_t new_saturation) {
    saturation = new_saturation;
}

void Graphics::set_color(std::uint32_t requested) {
    auto const applied = adjusted_color(requested);
    color = swaps_red_and_blue ? swapped(applied) : applied;
    auto const color_alpha = applied >> 24;
    effective_alpha = static_cast<std::uint8_t>((color_alpha * alpha + color_alpha) >> 8);
}

std::uint32_t Graphics::current_color() const {
    if (!swaps_red_and_blue) {
        return color;
    }
    PackedColor result;
    result.set_swapped_red_and_blue(color);
    return result.channels;
}

BlendMode Graphics::set_blend_mode(BlendMode mode) {
    auto const previous = blend_mode;
    blend_mode = mode;
    auto const& functions = graphics_functions();
    if (mode == BlendMode::additive) {
        blend_pixel = functions.add_pixel;
        blend_pixel_with_factor = functions.add_pixel_with_factor;
        return previous;
    }
    if (mode == BlendMode::alpha_blend) {
        blend_pixel = functions.alpha_blend_pixel;
        blend_pixel_with_factor = functions.alpha_blend_pixel_with_factor;
        return previous;
    }
    blend_pixel = functions.copy_pixel;
    blend_pixel_with_factor = functions.copy_pixel_with_factor;
    return previous;
}

void Graphics::set_gradient_color(std::int32_t corner, std::uint32_t requested) {
    auto const applied = adjusted_color(requested);
    auto const stored = swaps_red_and_blue ? swapped(applied) : applied;
    switch (static_cast<GradientCorner>(corner)) {
    case GradientCorner::top_left:
        gradient_top_left = stored;
        break;
    case GradientCorner::top_right:
        gradient_top_right = stored;
        break;
    case GradientCorner::bottom_right:
        gradient_bottom_right = stored;
        break;
    case GradientCorner::bottom_left:
        gradient_bottom_left = stored;
        break;
    }
    if (gradient_top_left == gradient_bottom_left && gradient_top_right == gradient_bottom_right) {
        gradient = &Graphics::horizontal_gradient_color;
        return;
    }
    if (gradient_top_left == gradient_top_right && gradient_bottom_left == gradient_bottom_right) {
        gradient = &Graphics::vertical_gradient_color;
        return;
    }
    gradient = &Graphics::bilinear_gradient_color;
}

void Graphics::set_gradient_rect(Rect const* rect) {
    gradient_rect = *rect;
    auto const rect_width = rect->width;
    gradient_horizontal_scale = rect_width == 0 ? 0.0f : 255.0f / static_cast<float>(rect_width);
    auto const rect_height = rect->height;
    gradient_vertical_scale = rect_height == 0 ? 0.0f : 255.0f / static_cast<float>(rect_height);
}

void Graphics::push_clip(Rect const* rect, bool expand) {
    auto const clip_width = rect->width > 0 ? rect->width : 0;
    auto const clip_height = rect->height > 0 ? rect->height : 0;
    clip_stack.push_back(Rect{.x = clip_left, .y = clip_top, .width = clip_right - clip_left, .height = clip_bottom - clip_top});
    auto const offset = translation();
    auto const left = rect->x + offset.x;
    auto const top = rect->y + offset.y;
    if (left > clip_left) {
        clip_left = left < width ? left : width;
    } else if (expand && left < clip_left) {
        clip_left = left > 0 ? left : 0;
    }
    if (top > clip_top) {
        clip_top = top < height ? top : height;
    } else if (expand && top < clip_top) {
        clip_top = top > 0 ? top : 0;
    }
    auto const right = left + clip_width;
    if (right < clip_right) {
        clip_right = right > 0 ? right : 0;
    } else if (expand && right > clip_right) {
        clip_right = right < width ? right : width;
    }
    auto const bottom = top + clip_height;
    if (bottom < clip_bottom) {
        clip_bottom = bottom > 0 ? bottom : 0;
    } else if (expand && bottom > clip_bottom) {
        clip_bottom = bottom < height ? bottom : height;
    }
}

void Graphics::pop_clip() {
    auto const& top = clip_stack.back();
    clip_left = top.x;
    clip_top = top.y;
    clip_right = top.width + top.x;
    clip_bottom = top.height + top.y;
    clip_stack.pop_back();
}

void Graphics::clip_rect(Rect* result) const {
    result->x = clip_left;
    result->y = clip_top;
    result->width = clip_right - clip_left;
    result->height = clip_bottom - clip_top;
}

bool Graphics::has_pushed_clip() const {
    return !clip_stack.empty();
}

void Graphics::set_font(Font* new_font) {
    if (font.get() == new_font) {
        return;
    }
    font = IntrusivePointer<Font>::retained(new_font);
}

void Graphics::fill_rect(Rect const* rect) {
    auto* const target = pixels.get();
    if (target == nullptr) {
        return;
    }
    auto const offset = translation();
    auto const rect_left = rect->x + offset.x;
    auto const rect_right = rect->width + rect_left;
    auto const rect_top = rect->y + offset.y;
    auto const rect_bottom = rect->height + rect_top;
    auto const left = rect_left > clip_left ? rect_left : clip_left;
    auto const top = rect_top > clip_top ? rect_top : clip_top;
    auto const right = rect_right < clip_right ? rect_right : clip_right;
    auto const bottom = rect_bottom < clip_bottom ? rect_bottom : clip_bottom;
    auto const columns = right - left;
    if (columns <= 0 || bottom <= top) {
        return;
    }
    auto const local_top = top - offset.y;
    auto const local_left = left - offset.x;
    auto const rows = bottom - top;
    auto const column_count = static_cast<std::uint32_t>(columns);
    if (!gradient_enabled) {
        auto const solid = color;
        if (blend_mode == BlendMode::copy) {
            for (std::int32_t row = 0; row < rows; ++row) {
                auto* destination = target + pixel_index(top + row, width, left);
                std::fill(destination, destination + column_count, solid);
            }
            return;
        }
        for (std::int32_t row = 0; row < rows; ++row) {
            auto* destination = pixels.get() +pixel_index(top + row, width, left);
            for (std::uint32_t column = 0; column < column_count; ++column) {
                blend_pixel(solid, destination);
                ++destination;
            }
        }
        return;
    }
    if (!gradient_enabled) {
        for (std::int32_t row = 0; row < rows; ++row) {
            auto* destination = pixels.get() +pixel_index(top + row, width, left);
            auto local_x = local_left;
            for (std::uint32_t column = 0; column < column_count; ++column) {
                auto const blend = blend_pixel;
                if (gradient_enabled) {
                    blend(gradient_color(local_x, local_top + row), destination);
                } else {
                    blend(color, destination);
                }
                ++destination;
                ++local_x;
            }
        }
        return;
    }
    if (blend_mode == BlendMode::copy) {
        if (gradient == &Graphics::vertical_gradient_color) {
            for (std::int32_t row = 0; row < rows; ++row) {
                auto const row_color = gradient_color(local_left, local_top + row);
                auto* destination = pixels.get() +pixel_index(top + row, width, left);
                std::fill(destination, destination + column_count, row_color);
            }
            return;
        }
        if (gradient == &Graphics::horizontal_gradient_color) {
            auto* const first_row = target + pixel_index(top, width, left);
            auto local_x = local_left;
            for (std::uint32_t column = 0; column < column_count; ++column) {
                first_row[column] = gradient_color(local_x, local_top);
                ++local_x;
            }
            if (rows < 2) {
                return;
            }
            auto* const current_pixels = pixels.get();
            for (std::int32_t row = 1; row < rows; ++row) {
                auto* destination = current_pixels + pixel_index(top + row, width, left);
                std::memmove(destination, first_row, column_count * sizeof(std::uint32_t));
            }
            return;
        }
    }
    for (std::int32_t row = 0; row < rows; ++row) {
        auto* destination = pixels.get() +pixel_index(top + row, width, left);
        auto local_x = local_left;
        for (std::uint32_t column = 0; column < column_count; ++column) {
            auto const blend = blend_pixel;
            blend(gradient_color(local_x, local_top + row), destination);
            ++destination;
            ++local_x;
        }
    }
}

bool Graphics::visible_part(Rect const* rect, Rect* result) const {
    if (pixels == nullptr) {
        return false;
    }
    auto const offset = translation();
    auto const rect_left = rect->x + offset.x;
    auto const rect_top = rect->y + offset.y;
    auto const rect_right = rect->width + rect_left;
    auto const rect_bottom = rect->height + rect_top;
    auto const left = std::max(rect_left, clip_left);
    auto const top = std::max(rect_top, clip_top);
    auto const right = std::min(rect_right, clip_right);
    auto const bottom = std::min(rect_bottom, clip_bottom);
    if (!(right > left && bottom > top)) {
        return false;
    }
    if (result != nullptr) {
        *result = {.x = left - offset.x, .y = top - offset.y, .width = right - left, .height = bottom - top};
    }
    return true;
}

void Graphics::draw_free_line(std::int32_t first_x, std::int32_t first_y, std::int32_t second_x, std::int32_t second_y) {
    auto x = first_x;
    auto y = first_y;
    auto const delta_x = second_x - first_x;
    auto const step_x = delta_x >= 0 ? static_cast<std::int32_t>(delta_x != 0) : -1;
    auto const distance_x = static_cast<std::uint32_t>(delta_x < 0 ? -delta_x : delta_x);
    auto const delta_y = second_y - first_y;
    auto const step_y = delta_y >= 0 ? static_cast<std::int32_t>(delta_y != 0) : -1;
    auto const distance_y = static_cast<std::uint32_t>(delta_y < 0 ? -delta_y : delta_y);
    if (distance_y > distance_x) {
        if (pixels == nullptr) {
            return;
        }
        auto const double_x = static_cast<std::int32_t>(distance_x << 1);
        auto const double_y = static_cast<std::int32_t>(distance_y << 1);
        auto error = double_x - static_cast<std::int32_t>(distance_y);
        for (std::uint32_t step = 0;;) {
            if (pixels != nullptr) {
                set_pixel(x, y);
            }
            while (error >= 0) {
                x += step_x;
                error -= double_y;
            }
            ++step;
            if (step == distance_y) {
                return;
            }
            error += double_x;
            y += step_y;
        }
    }
    if (second_x == first_x) {
        return;
    }
    if (pixels == nullptr) {
        return;
    }
    auto const double_y = static_cast<std::int32_t>(distance_y << 1);
    auto const double_x = static_cast<std::int32_t>(distance_x << 1);
    auto error = double_y - static_cast<std::int32_t>(distance_x);
    auto const steps = distance_x > 1 ? distance_x : 1u;
    for (std::uint32_t step = 0;;) {
        if (pixels != nullptr) {
            set_pixel(x, y);
        }
        while (error >= 0) {
            y += step_y;
            error -= double_x;
        }
        ++step;
        if (step == steps) {
            return;
        }
        error += double_y;
        x += step_x;
    }
}

void Graphics::set_pixel(std::int32_t x, std::int32_t y) {
    auto* const target = pixels.get();
    if (target == nullptr) {
        return;
    }
    auto const offset = translation();
    auto const pixel_x = offset.x + x;
    if (pixel_x < clip_left) {
        return;
    }
    auto const pixel_y = offset.y + y;
    if (pixel_y < clip_top || pixel_x >= clip_right || pixel_y >= clip_bottom) {
        return;
    }
    blend_pixel(color, target + pixel_index(pixel_y, width, pixel_x));
}

void Graphics::draw_bitmap(std::int32_t x, std::int32_t y, Bitmap const* bitmap) {
    if (bitmap == nullptr) {
        return;
    }
    draw_bitmap_region(x, y, bitmap, 0, 0, bitmap->size.width, bitmap->size.height);
}

void Graphics::set_pixel_color(std::int32_t x, std::int32_t y, std::uint32_t requested) {
    auto* const target = pixels.get();
    if (target == nullptr) {
        return;
    }
    auto const offset = translation();
    auto const pixel_x = offset.x + x;
    if (pixel_x < clip_left) {
        return;
    }
    auto const pixel_y = offset.y + y;
    if (pixel_y < clip_top || pixel_x >= clip_right || pixel_y >= clip_bottom) {
        return;
    }
    auto const applied = adjusted_color(requested);
    auto const stored = swaps_red_and_blue ? swapped(applied) : applied;
    target[pixel_index(pixel_y, width, pixel_x)] = stored;
}

std::uint32_t Graphics::pixel_at(std::int32_t x, std::int32_t y) const {
    constexpr std::uint32_t OUTSIDE = 0xff000000;
    if (pixels == nullptr) {
        return OUTSIDE;
    }
    auto const offset = translation();
    auto const pixel_x = offset.x + x;
    if (pixel_x < 0 || pixel_x >= width) {
        return OUTSIDE;
    }
    auto const pixel_y = offset.y + y;
    if (pixel_y < 0 || pixel_y >= height) {
        return OUTSIDE;
    }
    auto const value = pixels[pixel_index(pixel_y, width, pixel_x)];
    if (!swaps_red_and_blue) {
        return value;
    }
    PackedColor result;
    result.set_swapped_red_and_blue(value);
    return result.channels;
}

void Graphics::draw_line(std::int32_t first_x, std::int32_t first_y, std::int32_t second_x, std::int32_t second_y) {
    if (first_x == second_x && first_y == second_y) {
        return;
    }
    auto start_x = first_x;
    auto end_x = second_x;
    if (first_x > second_x) {
        start_x = second_x + 1;
        end_x = first_x + 1;
    } else if (first_x == second_x) {
        end_x = first_x + 1;
    }
    auto start_y = first_y;
    auto end_y = second_y;
    if (first_y > second_y) {
        start_y = second_y + 1;
        end_y = first_y + 1;
    } else if (first_y == second_y) {
        end_y = first_y + 1;
    }
    auto* const target = pixels.get();
    if (target == nullptr) {
        return;
    }
    auto const offset = translation();
    auto const left = std::max(offset.x + start_x, clip_left);
    auto const top = std::max(offset.y + start_y, clip_top);
    auto const right = std::min(offset.x + end_x, clip_right);
    auto const bottom = std::min(offset.y + end_y, clip_bottom);
    auto const columns = right - left;
    if (columns <= 0 || bottom <= top) {
        return;
    }
    if (first_x == second_x) {
        auto const rows = bottom - top;
        if (rows < 1) {
            return;
        }
        auto const line_color = color;
        auto* destination = target + pixel_index(top, width, offset.x + first_x);
        for (auto row = rows; row != 0; --row) {
            blend_pixel(line_color, destination);
            destination += width;
        }
        return;
    }
    if (first_y == second_y) {
        if (columns < 1) {
            return;
        }
        auto const line_color = color;
        auto* destination = target + pixel_index(offset.y + first_y, width, left);
        for (auto column = static_cast<std::int64_t>(columns); column != 0; --column) {
            blend_pixel(line_color, destination);
            ++destination;
        }
        return;
    }
    draw_free_line(first_x, first_y, second_x, second_y);
}

void Graphics::draw_thick_line(std::int32_t first_x, std::int32_t first_y, std::int32_t second_x, std::int32_t second_y,
                               std::int32_t thickness) {
    if (thickness < 1) {
        return;
    }
    draw_line(first_x, first_y, second_x, second_y);
    auto remaining = thickness - 1;
    if (remaining == 0) {
        return;
    }
    if (first_x == second_x) {
        auto x = first_x + 1;
        for (; remaining != 0; --remaining) {
            draw_line(x, first_y, x, second_y);
            ++x;
        }
        return;
    }
    if (first_y != second_y) {
        return;
    }
    auto y = first_y + 1;
    for (; remaining != 0; --remaining) {
        draw_line(first_x, y, second_x, y);
        ++y;
    }
}

void Graphics::draw_rect(Rect const* rect) {
    if (rect->width < 1 || rect->height < 1) {
        return;
    }
    draw_line(rect->x, rect->y, rect->width + rect->x - 1, rect->y);
    auto const right = rect->x + rect->width - 1;
    draw_line(right, rect->y, right, rect->y + rect->height - 1);
    auto const bottom = rect->y + rect->height - 1;
    draw_line(rect->x + rect->width - 1, bottom, rect->x, bottom);
    draw_line(rect->x, rect->y + rect->height - 1, rect->x, rect->y);
}

void Graphics::draw_thick_rect(Rect const* rect, std::int32_t thickness) {
    if (thickness < 1) {
        return;
    }
    std::int32_t shrink = 0;
    for (std::int32_t inset = 0; inset != thickness; ++inset) {
        Rect border = *rect;
        border.x += inset;
        border.y += inset;
        border.width += shrink;
        border.height += shrink;
        if (border.width >= 1 && border.height >= 1) {
            draw_rect(&border);
        }
        shrink -= 2;
    }
}

void Graphics::text_position(std::int32_t* x, std::int32_t* y) const {
    *x = round_to_integer(text_x);
    *y = text_y;
}

void Graphics::draw_glyph(RasterFont* glyph_font, std::uint32_t character, float* pen_x, std::int32_t pen_y) {
    GlyphMetrics metrics{};
    if (!glyph_font->glyph_metrics(character, &metrics)) {
        return;
    }
    auto const glyph_height = static_cast<std::uint32_t>(glyph_font->height());
    auto const kerned = *pen_x + metrics.kerning;
    auto const advanced = metrics.advance + (metrics.left_bearing + (metrics.width + kerned));
    auto const glyph_x = round_to_integer(kerned);
    *pen_x = advanced;
    auto const left = clip_left > glyph_x ? clip_left : glyph_x;
    auto const top = clip_top > pen_y ? clip_top : pen_y;
    auto const glyph_right = metrics.pixel_width + glyph_x;
    auto const right = glyph_right < clip_right ? glyph_right : clip_right;
    auto const glyph_bottom = static_cast<std::int32_t>(glyph_height + static_cast<std::uint32_t>(pen_y));
    auto const bottom = glyph_bottom < clip_bottom ? glyph_bottom : clip_bottom;
    auto const columns = right - left;
    if (columns <= 0 || bottom <= top) {
        return;
    }
    auto const text_color = color;
    auto const swaps = swaps_red_and_blue;
    glyph_font->begin_glyph();
    auto const first_column = left - glyph_x;
    for (auto row = top; row != bottom; ++row) {
        auto const glyph_row = row - pen_y;
        auto* destination = pixels.get() +pixel_index(row, width, left);
        auto glyph_column = first_column;
        for (auto remaining = columns; remaining != 0; --remaining) {
            glyph_font->draw_glyph_pixel(glyph_column, glyph_row, destination, text_color, swaps);
            ++destination;
            ++glyph_column;
        }
    }
}

void Graphics::copy_to_bitmap(Bitmap* target, Rect const* area) const {
    if (target == nullptr || pixels == nullptr) {
        return;
    }
    if (width != target->size.width || height != target->size.height) {
        return;
    }
    if (height - 1 < 0 || width < 1) {
        return;
    }
    auto target_row = height - 1;
    for (std::int64_t row = 0; row < static_cast<std::int64_t>(height); ++row) {
        auto const row_number = static_cast<std::int64_t>(target_row);
        for (std::int64_t column = 0; column < static_cast<std::int64_t>(width); ++column) {
            if (area != nullptr) {
                auto const area_x = static_cast<std::int64_t>(area->x);
                auto const area_y = static_cast<std::int64_t>(area->y);
                if (column < area_x || row < area_y || column >= static_cast<std::int64_t>(area->width) + area_x ||
                    row >= static_cast<std::int64_t>(area->height) + area_y) {
                    continue;
                }
            }
            auto value = pixels[pixel_index(static_cast<std::int32_t>(row), width, static_cast<std::int32_t>(column))];
            if (swaps_red_and_blue) {
                PackedColor converted;
                converted.set_swapped_red_and_blue(value);
                value = converted.channels;
            }
            target->pixels[row_number * static_cast<std::int64_t>(target->size.width) + column] = value;
        }
        target_row = static_cast<std::int32_t>(row_number) - 1;
    }
}

void Graphics::print_text(std::int32_t x, std::int32_t y, LabelAlignment horizontal_alignment, LabelAlignment vertical_alignment,
                          std::string const& text) {
    assign_wide_from_utf8(converted_text, text.c_str());
    draw_wide_text(x, y, horizontal_alignment, vertical_alignment, converted_text.data(), converted_text.size());
}

void Graphics::print_c_text(std::int32_t x, std::int32_t y, LabelAlignment horizontal_alignment, LabelAlignment vertical_alignment, char const* text) {
    assign_wide_from_utf8(converted_text, text);
    draw_wide_text(x, y, horizontal_alignment, vertical_alignment, converted_text.data(), converted_text.size());
}

void Graphics::text_out(GUIObject* object, std::int32_t x, std::int32_t y, char const* method) {
    if (std::strcmp(method, "label") == 0) {
        auto* view = object->as_view();
        if (view == nullptr) {
            return;
        }
        auto* label = view->as_label_view();
        if (label == nullptr) {
            return;
        }
        auto const& area = label->rect;
        auto const half_width = area.width / 2;
        auto const half_height = area.height / 2;
        auto const horizontal_alignment = label->horizontal_alignment;
        auto const vertical_alignment = label->vertical_alignment;
        auto const centered_x = horizontal_alignment != LabelAlignment::fill ? x : x + half_width;
        auto const centered_y = vertical_alignment != LabelAlignment::fill ? y : y + half_height;
        auto const aligned_x = horizontal_alignment == LabelAlignment::end ? area.width + x : centered_x;
        auto const aligned_y = vertical_alignment == LabelAlignment::end ? area.height + y : centered_y;
        auto const& text = label->wide_text;
        draw_wide_text(aligned_x, aligned_y, horizontal_alignment, vertical_alignment, text.data(), text.size());
        return;
    }
    auto const is_centered = std::strcmp(method, "title") != 0;
    if (is_centered && std::strcmp(method, "centeredTitle") != 0) {
        return;
    }
    auto const alignment = is_centered ? LabelAlignment::fill : LabelAlignment::start;
    auto* view = object->as_view();
    if (view == nullptr) {
        auto const& text = object->wide_text;
        draw_wide_text(x, y, alignment, alignment, text.data(), text.size());
        return;
    }
    auto const title = view->title_text();
    assign_wide_from_utf8(converted_text, title.c_str());
    draw_wide_text(x, y, alignment, alignment, converted_text.data(), converted_text.size());
}

void Graphics::draw_wide_text(std::int32_t x, std::int32_t y, LabelAlignment horizontal_alignment, LabelAlignment vertical_alignment,
                              wchar_t const* text, std::size_t length) {
    if (pixels == nullptr || length == 0 || font == nullptr) {
        return;
    }
    auto* const current_font = font.get();
    auto const offset = translation();
    auto const line_start = line_start_x;
    text_x = static_cast<float>(offset.x + x);
    text_y = offset.y + y;
    if (horizontal_alignment == LabelAlignment::fill) {
        text_x = text_x - std::floor(current_font->text_width(text, length) * 0.5f);
    } else if (horizontal_alignment == LabelAlignment::end) {
        text_x = text_x - std::ceil(current_font->text_width(text, length));
    }
    if (vertical_alignment == LabelAlignment::end || vertical_alignment == LabelAlignment::fill) {
        auto const height = vertical_alignment == LabelAlignment::fill ? current_font->height() * 0.5f : std::ceil(current_font->height());
        text_y = text_y - rounded_half_away(height);
    }
    auto const line_step = rounded_half_away(current_font->line_spacing());
    auto const line_start_position = static_cast<float>(line_start + offset.x);
    if (auto* raster = current_font->as_raster_font(); raster != nullptr) {
        raster->reset_kerning();
        for (std::size_t index = 0; index != length; ++index) {
            auto const character = static_cast<std::uint32_t>(text[index]);
            if (character == 9) {
                for (auto remaining = tab_width; remaining != 0; --remaining) {
                    draw_glyph(raster, 0x20, &text_x, text_y);
                }
            } else if (character == 13) {
                continue;
            } else if (character == 10) {
                text_x = line_start_position;
                text_y = text_y + line_step;
                raster->reset_kerning();
            } else {
                draw_glyph(raster, character, &text_x, text_y);
            }
        }
    } else {
        return;
    }
    text_x = text_x - static_cast<float>(offset.x);
    text_y = text_y - offset.y;
}

Graphics::~Graphics() = default;

namespace {
constexpr float PIXEL_CENTER = 0.5f;
}

std::uint32_t Graphics::fill_color(std::int32_t x, std::int32_t y) const {
    if (gradient_enabled) {
        return gradient_color(x, y);
    }
    return color;
}

bool Graphics::is_visible_pixel(Point offset, std::int32_t x, std::int32_t y) const {
    auto const pixel_x = offset.x + x;
    auto const pixel_y = offset.y + y;
    return pixel_x >= clip_left && pixel_y >= clip_top && pixel_x < clip_right && pixel_y < clip_bottom;
}

namespace {
struct ArcStep {
    std::int32_t whole = 0;
    float fraction = 0.0f;
    float remainder = 0.0f;
};

ArcStep arc_step(std::int32_t squared_radius, std::int32_t row) {
    auto const extent = std::sqrt(static_cast<float>(squared_radius - row * row));
    auto const whole = static_cast<std::int32_t>(extent);
    auto const fraction = extent - static_cast<float>(static_cast<std::int32_t>(extent));
    return {.whole = whole, .fraction = fraction, .remainder = 1.0f - fraction};
}
}

void Graphics::blend_antialiased_pixel(std::int32_t x, std::int32_t y, float factor) {
    auto const offset = translation();
    auto const pixel_x = offset.x + x;
    auto const pixel_y = offset.y + y;
    if (pixel_x < clip_left || pixel_y < clip_top || pixel_x >= clip_right || pixel_y >= clip_bottom) {
        return;
    }
    auto const index = static_cast<std::uint32_t>(width * pixel_y + pixel_x);
    blend_pixel_with_factor(color, pixels.get() +index, factor);
}

RowSpan& Graphics::row_span(std::int64_t row) {
    return row_spans[static_cast<std::size_t>(row)];
}

void Graphics::fill_pixel(std::int32_t x, std::int32_t y) {
    if (pixels == nullptr) {
        return;
    }
    auto const offset = translation();
    if (!is_visible_pixel(offset, x, y)) {
        return;
    }
    auto const value = fill_color(x, y);
    blend_pixel(value, pixels.get() +pixel_index(offset.y + y, width, offset.x + x));
}

void Graphics::fill_pixel_with_factor(std::int32_t x, std::int32_t y, float factor) {
    if (pixels == nullptr) {
        return;
    }
    auto const offset = translation();
    if (!is_visible_pixel(offset, x, y)) {
        return;
    }
    auto const value = fill_color(x, y);
    blend_pixel_with_factor(value, pixels.get() +pixel_index(offset.y + y, width, offset.x + x), factor);
}

bool Graphics::is_visible_area(Point offset, std::int32_t left, std::int32_t top, std::int32_t right, std::int32_t bottom) const {
    auto const visible_left = std::max(offset.x + left, clip_left);
    auto const visible_top = std::max(offset.y + top, clip_top);
    auto const visible_right = std::min(offset.x + right, clip_right);
    auto const visible_bottom = std::min(offset.y + bottom, clip_bottom);
    return visible_right > visible_left && visible_bottom > visible_top;
}

void Graphics::draw_antialiased_line(float first_x, float first_y, float second_x, float second_y) {
    std::array<Vector2<float>, 2> const points = {
        Vector2<float>{.x = first_x + PIXEL_CENTER, .y = first_y + PIXEL_CENTER},
        Vector2<float>{.x = second_x + PIXEL_CENTER, .y = second_y + PIXEL_CENTER},
    };
    draw_antialiased_polyline(points.data(), points.size(), false);
}

void Graphics::draw_antialiased_polyline(Vector2<float> const* points, std::size_t count, bool closed) {
    if (count < 2) {
        return;
    }
    auto minimum_x = points[0].x;
    auto minimum_y = points[0].y;
    auto maximum_y = minimum_y;
    auto maximum_x = minimum_x;
    for (std::size_t index = 1; index < count; ++index) {
        auto const x = points[index].x;
        minimum_x = x < minimum_x ? x : minimum_x;
        maximum_x = x > maximum_x ? x : maximum_x;
        auto const y = points[index].y;
        minimum_y = y < minimum_y ? y : minimum_y;
        maximum_y = y > maximum_y ? y : maximum_y;
    }
    auto const segments = static_cast<std::size_t>(static_cast<std::uint32_t>(closed)) - 1 + count;
    auto const half_thickness = scale() * 0.5f;
    auto const first_column = static_cast<std::int32_t>(std::floor(minimum_x - half_thickness));
    auto const last_column = static_cast<std::int32_t>(std::ceil(maximum_x + half_thickness));
    auto const first_row = static_cast<std::int32_t>(std::floor(minimum_y - half_thickness));
    auto const last_row = static_cast<std::int32_t>(std::ceil(maximum_y + half_thickness));
    auto const offset = translation();
    auto const left = std::max(offset.x + first_column, clip_left);
    auto const right = std::min(offset.x + last_column, clip_right);
    auto const top = std::max(offset.y + first_row, clip_top);
    auto const bottom = std::min(offset.y + last_row, clip_bottom);
    if (!(top < bottom && left < right && segments != 0)) {
        return;
    }
    auto const start_x = left - offset.x;
    auto const end_x = right - offset.x;
    auto const end_y = bottom - offset.y;
    auto const widened = static_cast<double>(half_thickness) + 0.5;
    auto const reach = static_cast<float>(widened * widened);
    auto const last_segment = segments - 1;
    for (auto y = top - offset.y; y < end_y; ++y) {
        auto const sample_y = static_cast<float>(y) + PIXEL_CENTER;
        for (auto x = start_x; x < end_x; ++x) {
            Vector3<float> const sample = {.x = static_cast<float>(x) + PIXEL_CENTER, .y = sample_y, .z = 0.0f};
            auto coverage = 0.0f;
            for (std::size_t segment = 0; segment != segments; ++segment) {
                auto const next = closed && segment == last_segment ? 0 : segment + 1;
                auto const& from = points[segment];
                auto const& to = points[next];
                Vector3<float> const start = {.x = from.x, .y = from.y, .z = 0.0f};
                Vector3<float> const direction = {.x = to.x - from.x, .y = to.y - from.y, .z = 0.0f - 0.0f};
                auto parameter = 0.0f;
                auto const squared_distance = squared_distance_to_segment(sample, start, direction, parameter);
                if (!(squared_distance < reach)) {
                    continue;
                }
                auto const distance = std::sqrt(squared_distance);
                auto const inner = distance - half_thickness;
                if (!(inner < PIXEL_CENTER)) {
                    continue;
                }
                auto const clamped_inner = std::fmax(inner, -PIXEL_CENTER);
                auto const clamped_outer = std::fmin(half_thickness + distance, PIXEL_CENTER);
                auto const covered = clamped_outer - clamped_inner;
                coverage = coverage < covered ? covered : coverage;
            }
            if (coverage <= 0.0f || pixels == nullptr) {
                continue;
            }
            auto const position = translation();
            auto const pixel_x = position.x + x;
            auto const pixel_y = position.y + y;
            if (pixel_x < clip_left || pixel_y < clip_top || pixel_x >= clip_right || pixel_y >= clip_bottom) {
                continue;
            }
            auto const factor = std::fmin(coverage, 1.0f);
            auto const index = static_cast<std::uint32_t>(width * pixel_y + pixel_x);
            blend_pixel_with_factor(color, pixels.get() +index, factor);
        }
    }
}

void Graphics::draw_circle(std::int32_t center_x, std::int32_t center_y, std::int32_t radius) {
    if (radius < 1) {
        return;
    }
    auto const squared_radius = radius * radius;
    for (std::int32_t row = 0; row != radius; ++row) {
        if (pixels == nullptr) {
            continue;
        }
        auto const step = arc_step(squared_radius, row);
        auto const near = step.whole;
        auto const far = step.whole + 1;
        blend_antialiased_pixel(near + center_x, row + center_y, step.remainder);
        blend_antialiased_pixel(far + center_x, row + center_y, step.fraction);
        blend_antialiased_pixel(near + center_x, center_y - row, step.remainder);
        blend_antialiased_pixel(far + center_x, center_y - row, step.fraction);
        blend_antialiased_pixel(center_x - near, center_y - row, step.remainder);
        blend_antialiased_pixel(center_x - far, center_y - row, step.fraction);
        blend_antialiased_pixel(center_x - near, row + center_y, step.remainder);
        blend_antialiased_pixel(center_x - far, row + center_y, step.fraction);
        blend_antialiased_pixel(row + center_x, near + center_y, step.remainder);
        blend_antialiased_pixel(row + center_x, far + center_y, step.fraction);
        blend_antialiased_pixel(row + center_x, center_y - near, step.remainder);
        blend_antialiased_pixel(row + center_x, center_y - far, step.fraction);
        blend_antialiased_pixel(center_x - row, center_y - near, step.remainder);
        blend_antialiased_pixel(center_x - row, center_y - far, step.fraction);
        blend_antialiased_pixel(center_x - row, near + center_y, step.remainder);
        blend_antialiased_pixel(center_x - row, far + center_y, step.fraction);
    }
}

void Graphics::draw_rounded_rect(Rect const* rect, std::int32_t radius, std::int32_t thickness) {
    if (thickness < 1) {
        return;
    }
    auto layer_radius = radius;
    auto shrink = 0;
    for (std::int32_t layer = 0; layer != thickness; ++layer) {
        Rect const layered = {.x = rect->x + layer, .y = rect->y + layer, .width = shrink + rect->width, .height = shrink + rect->height};
        if (layered.width >= 1 && layered.height >= 1) {
            draw_rounded_outline(&layered, layer_radius > 0 ? layer_radius : 0);
        }
        --layer_radius;
        shrink -= 2;
    }
}

void Graphics::draw_rounded_outline(Rect const* rect, std::int32_t radius) {
    if (radius == 0) {
        draw_line(rect->x + 1, rect->y, rect->x + rect->width - 1, rect->y);
        if (rect->height != 1) {
            auto const bottom = rect->height + rect->y - 1;
            draw_line(rect->x + 1, bottom, rect->x + rect->width - 1, bottom);
        }
        draw_line(rect->x, rect->y, rect->x, rect->height + rect->y);
        if (rect->width != 1) {
            auto const right = rect->width + rect->x - 1;
            draw_line(right, rect->y, right, rect->height + rect->y);
        }
        return;
    }
    if (rect->width < 2 * radius || radius < 0 || rect->height < 2 * radius) {
        return;
    }
    auto const inset = radius + 1;
    auto const outset = -radius - 1;
    draw_line(rect->x + inset, rect->y, rect->width + outset + rect->x, rect->y);
    auto const bottom = rect->y + rect->height - 1;
    draw_line(rect->x + inset, bottom, rect->x + outset + rect->width, bottom);
    draw_line(rect->x, rect->y + inset, rect->x, rect->y + outset + rect->height);
    auto const right = rect->x + rect->width - 1;
    draw_line(right, rect->y + inset, right, rect->y + outset + rect->height);
    auto const squared_radius = radius * radius;
    for (std::int32_t row = 0; row != radius; ++row) {
        if (pixels == nullptr) {
            continue;
        }
        auto const step = arc_step(squared_radius, row);
        auto const& area = *rect;
        auto const inner = step.whole - radius - 1;
        auto const outer = step.whole - radius;
        auto const shifted = row - radius - 1;
        auto const near = radius - step.whole;
        auto const far = radius - step.whole - 1;
        auto const remaining = radius - row;
        auto const right_edge = area.x + area.width;
        auto const bottom_edge = area.y + area.height;
        blend_antialiased_pixel(right_edge + inner, bottom_edge + shifted, step.remainder);
        blend_antialiased_pixel(right_edge + outer, bottom_edge + shifted, step.fraction);
        blend_antialiased_pixel(right_edge + shifted, bottom_edge + inner, step.remainder);
        blend_antialiased_pixel(right_edge + shifted, bottom_edge + outer, step.fraction);
        blend_antialiased_pixel(area.x + near, area.y + remaining, step.remainder);
        blend_antialiased_pixel(area.x + far, area.y + remaining, step.fraction);
        blend_antialiased_pixel(area.x + remaining, area.y + near, step.remainder);
        blend_antialiased_pixel(area.x + remaining, area.y + far, step.fraction);
        blend_antialiased_pixel(right_edge + inner, area.y + remaining, step.remainder);
        blend_antialiased_pixel(right_edge + outer, area.y + remaining, step.fraction);
        blend_antialiased_pixel(right_edge + shifted, area.y + near, step.remainder);
        blend_antialiased_pixel(right_edge + shifted, area.y + far, step.fraction);
        blend_antialiased_pixel(area.x + near, bottom_edge + shifted, step.remainder);
        blend_antialiased_pixel(area.x + far, bottom_edge + shifted, step.fraction);
        blend_antialiased_pixel(area.x + remaining, bottom_edge + inner, step.remainder);
        blend_antialiased_pixel(area.x + remaining, bottom_edge + outer, step.fraction);
    }
}

void Graphics::add_polygon_edge(Point const* from, Point const* to, std::int32_t extension) {
    auto const from_y = from->y;
    auto const to_y = to->y;
    if (from_y == to_y) {
        return;
    }
    auto const downwards = from_y < to_y;
    auto const top = downwards ? from_y : to_y;
    auto x = downwards ? from->x : to->x;
    auto const end_x = downwards ? to->x : from->x;
    auto const bottom = from_y > to_y ? from_y : to_y;
    auto const last = bottom + extension;
    if (top < span_top) {
        span_top = top > clip_top ? top : clip_top;
    }
    if (last > span_bottom) {
        span_bottom = clip_bottom < last ? clip_bottom : last;
    }
    if (end_x == x) {
        for (auto row = static_cast<std::int64_t>(top); row < static_cast<std::int64_t>(last); ++row) {
            if (row < clip_top || row >= clip_bottom) {
                continue;
            }
            row_span(row).widen(x);
        }
        return;
    }
    auto const distance_x = end_x - x;
    auto const step = distance_x >= 1 ? 1 : -1;
    auto const absolute_x = distance_x < 0 ? -distance_x : distance_x;
    if (top >= last) {
        return;
    }
    auto const twice_x = absolute_x * 2;
    auto const distance_y = bottom - top;
    auto error = twice_x - distance_y;
    auto const twice_y = distance_y * 2;
    for (auto row = static_cast<std::int64_t>(top); row != static_cast<std::int64_t>(last); ++row) {
        if (row >= clip_top && row < clip_bottom) {
            row_span(row).widen(x);
        }
        if (error >= 0) {
            do {
                x += step;
                error -= twice_y;
            } while (error >= 0);
        }
        error += twice_x;
    }
}

void Graphics::fill_polygon(Point const* points, std::int32_t count, bool inclusive) {
    if (count < 3) {
        return;
    }
    auto flat = inclusive;
    if (inclusive) {
        for (std::int32_t index = 1; index < count; ++index) {
            if (points[index].y != points[0].y) {
                flat = false;
                break;
            }
        }
    }
    if (flat) {
        auto minimum = points[0].x;
        auto maximum = points[0].x;
        for (std::int32_t index = 0; index < count; ++index) {
            auto const x = points[index].x;
            minimum = x < minimum ? x : minimum;
            maximum = x > maximum ? x : maximum;
        }
        if (minimum > maximum + 1 || pixels == nullptr) {
            return;
        }
        auto const y = points[0].y;
        for (auto x = minimum;; ++x) {
            if (pixels != nullptr) {
                auto const offset = translation();
                auto const pixel_x = offset.x + x;
                auto const pixel_y = offset.y + y;
                if (pixel_x >= clip_left && pixel_y >= clip_top && pixel_x < clip_right && pixel_y < clip_bottom) {
                    auto const row_width = width;
                    auto const blend = blend_pixel;
                    auto const value = fill_color(x, y);
                    blend(value, pixels.get() +pixel_index(pixel_y, row_width, pixel_x));
                }
            }
            if (x > maximum) {
                return;
            }
        }
    }
    if (pixels == nullptr) {
        return;
    }
    auto const offset = translation();
    span_top = clip_bottom;
    span_bottom = clip_top;
    auto const span_count = row_spans.size();
    for (auto row = clip_top; row < clip_bottom; ++row) {
        ASSERT_VECTOR_INDEX(static_cast<std::size_t>(static_cast<std::int64_t>(row)), span_count);
        row_span(row) = {.left = clip_right, .right = clip_left};
    }
    for (std::int32_t index = 0; index < count; ++index) {
        auto const& next = index == count - 1 ? points[0] : points[index + 1];
        Point const from = {.x = points[index].x + offset.x, .y = points[index].y + offset.y};
        Point const to = {.x = next.x + offset.x, .y = next.y + offset.y};
        add_polygon_edge(&from, &to, inclusive);
    }
    for (auto row = static_cast<std::int64_t>(span_top); row < static_cast<std::int64_t>(span_bottom); ++row) {
        ASSERT(row >= clip_top && row < clip_bottom);
        auto const& span = row_span(row);
        auto const left = span.left > clip_left ? span.left : clip_left;
        auto const extended = span.right + static_cast<std::int32_t>(inclusive);
        auto const right = extended < clip_right ? extended : clip_right;
        if (left >= right) {
            continue;
        }
        auto const y = static_cast<std::int32_t>(row) - offset.y;
        for (auto x = left; x != right; ++x) {
            auto const blend = blend_pixel;
            auto const value = fill_color(x - offset.x, y);
            blend(value, pixels.get() +pixel_index(static_cast<std::int32_t>(row), width, x));
        }
    }
}

void Graphics::fill_rounded_rect(Rect const* rect, std::int32_t radius) {
    if (radius == 0) {
        fill_rect(rect);
        return;
    }
    if (rect->width < radius * 2 || radius < 0 || rect->height < radius * 2) {
        return;
    }
    auto const inset = radius + 1;
    auto const doubled_inset = inset * 2;
    Rect const top_strip = {.x = rect->x + inset, .y = rect->y, .width = rect->width - doubled_inset, .height = inset};
    fill_rect(&top_strip);
    Rect const middle_strip = {.x = rect->x, .y = rect->y + inset, .width = rect->width, .height = rect->height - doubled_inset};
    fill_rect(&middle_strip);
    Rect const bottom_strip = {.x = rect->x + inset,
                               .y = rect->y + ~radius + rect->height,
                               .width = rect->width - doubled_inset,
                               .height = inset};
    fill_rect(&bottom_strip);
    if (pixels == nullptr) {
        return;
    }
    auto const offset = translation();
    auto const left = rect->x;
    auto const top = rect->y;
    auto const right = rect->x + rect->width;
    auto const bottom = rect->y + rect->height;
    auto const corner_visible = is_visible_area(offset, left, top, left + radius, top + radius) ||
                                is_visible_area(offset, right - radius, top, right, top + radius) ||
                                is_visible_area(offset, left, bottom - radius, left + radius, bottom) ||
                                is_visible_area(offset, right - radius, bottom - radius, right, bottom);
    if (!corner_visible) {
        return;
    }
    auto const squared_radius = static_cast<std::uint32_t>(radius * radius);
    auto const far_x = left + rect->width - radius - 1;
    auto const far_y = top + rect->height - radius - 1;
    auto const near_x = left + radius;
    auto const near_y = top + radius;
    for (std::int32_t column = 0; column != radius; ++column) {
        for (std::int32_t row = 0; row != radius; ++row) {
            if (static_cast<std::uint32_t>(row * row + column * column) >= squared_radius) {
                continue;
            }
            fill_pixel(far_x + column, far_y + row);
            fill_pixel(far_x + column, near_y - row);
            fill_pixel(near_x - column, near_y - row);
            fill_pixel(near_x - column, far_y + row);
        }
    }
    for (std::int32_t step = 0; step != radius; ++step) {
        auto const squared_step = step * step;
        auto const arc = arc_step(radius * radius, step);
        auto const whole = arc.whole;
        auto const mirrored = near_y - step;
        auto const mirrored_x = near_x - step;
        auto const far_step_x = far_x + step;
        auto const far_step_y = far_y + step;
        if (static_cast<std::uint32_t>(whole * whole + squared_step) >= squared_radius && pixels != nullptr) {
            fill_pixel_with_factor(far_x + whole, far_step_y, arc.remainder);
            fill_pixel_with_factor(far_step_x, far_y + whole, arc.remainder);
            fill_pixel_with_factor(near_x - whole, mirrored, arc.remainder);
            fill_pixel_with_factor(mirrored_x, near_y - whole, arc.remainder);
            fill_pixel_with_factor(far_x + whole, mirrored, arc.remainder);
            fill_pixel_with_factor(far_step_x, near_y - whole, arc.remainder);
            fill_pixel_with_factor(near_x - whole, far_step_y, arc.remainder);
            fill_pixel_with_factor(mirrored_x, far_y + whole, arc.remainder);
        }
        if (static_cast<std::uint32_t>((whole + 1) * (whole + 1) + squared_step) >= squared_radius && pixels != nullptr) {
            fill_pixel_with_factor(far_x + whole + 1, far_step_y, arc.fraction);
            fill_pixel_with_factor(far_step_x, far_y + whole + 1, arc.fraction);
            fill_pixel_with_factor(near_x - whole - 1, mirrored, arc.fraction);
            fill_pixel_with_factor(mirrored_x, near_y - whole - 1, arc.fraction);
            fill_pixel_with_factor(far_x + whole + 1, mirrored, arc.fraction);
            fill_pixel_with_factor(far_step_x, near_y - whole - 1, arc.fraction);
            fill_pixel_with_factor(near_x - whole - 1, far_step_y, arc.fraction);
            fill_pixel_with_factor(mirrored_x, far_y + whole + 1, arc.fraction);
        }
    }
}

Graphics::Graphics(bool swaps_channels) {
    swaps_red_and_blue = swaps_channels;
    auto const opaque_black = PackedColor{.channels = 0xff000000};
    auto const initial_color = swaps_channels ? opaque_black.swapped_red_and_blue() : opaque_black.channels;
    color = initial_color;
    saturation = 0xff;
    gradient_top_left = initial_color;
    gradient_bottom_left = initial_color;
    gradient_top_right = initial_color;
    gradient_bottom_right = initial_color;
    auto const& functions = graphics_functions();
    gradient = &Graphics::vertical_gradient_color;
    blend_pixel = functions.copy_pixel;
    blend_pixel_with_factor = functions.copy_pixel_with_factor;
    alpha = 0xff;
    effective_alpha = 0xff;
}

void Graphics::reset() {
    std :: uint32_t initial = 0xff000000;
    if (swaps_red_and_blue) {
        PackedColor const black = {.channels = 0xff000000};
        initial = black.swapped_red_and_blue();
    }
    effective_alpha = 0xff;
    saturation = 0xff;
    gradient_bottom_left = initial;
    gradient_top_right = initial;
    color = initial;
    gradient_top_left = initial;
    gradient_bottom_right = initial;
    auto const& functions = graphics_functions();
    gradient = &Graphics::vertical_gradient_color;
    blend_mode = BlendMode::copy;
    gradient_enabled = false;
    gradient_rect = {};
    gradient_horizontal_scale = 0.0f;
    gradient_vertical_scale = 0.0f;
    blend_pixel = functions.copy_pixel;
    blend_pixel_with_factor = functions.copy_pixel_with_factor;
    font.reset();
    text_y = 0;
    line_start_x = 0;
    text_x = 0.0f;
    alpha = 0xff;
    pixels.reset();
    clip_left = 0;
    clip_top = 0;
    width = 0;
    height = 0;
    span_top = 0;
    span_bottom = 0;
    clip_right = 0;
    clip_bottom = 0;
    row_spans.clear();
}

void Graphics::reset_state() {
    auto initial = 0xff000000;
    if (swaps_red_and_blue) {
        PackedColor const black = {.channels = 0xff000000};
        initial = black.swapped_red_and_blue();
    }
    effective_alpha = 0xff;
    saturation = 0xff;
    gradient_bottom_left = initial;
    gradient_top_right = initial;
    color = initial;
    gradient_top_left = initial;
    gradient_bottom_right = initial;
    auto const& functions = graphics_functions();
    gradient = &Graphics::vertical_gradient_color;
    blend_mode = BlendMode::copy;
    gradient_enabled = false;
    gradient_rect = {};
    gradient_horizontal_scale = 0.0f;
    gradient_vertical_scale = 0.0f;
    blend_pixel = functions.copy_pixel;
    blend_pixel_with_factor = functions.copy_pixel_with_factor;
    font.reset();
    text_y = 0;
    line_start_x = 0;
    text_x = 0.0f;
}

std::uint32_t* Graphics::allocate_pixels(std::int32_t new_width, std::int32_t new_height) {
    pixels.reset();
    auto const pixel_count = static_cast<std::int64_t>(new_height * new_width);
    pixels.reset(static_cast<std::uint32_t*>(allocate_aligned_memory(static_cast<std::size_t>(pixel_count * 4))));
    width = new_width;
    height = new_height;
    clip_left = 0;
    clip_top = 0;
    clip_right = new_width;
    clip_bottom = new_height;
    span_top = 0;
    span_bottom = 0;
    auto const rows = static_cast<std::size_t>(static_cast<std::int64_t>(new_height));
    row_spans.resize(rows);
    return pixels.get();
}

void Graphics::release_pixels() {
    pixels.reset();
    width = 0;
    height = 0;
    clip_left = 0;
    clip_top = 0;
    clip_right = 0;
    clip_bottom = 0;
    span_top = 0;
    span_bottom = 0;
    row_spans.clear();
}
}
