#include "engine/gui/gui_graphics.hpp"

#include "engine/bitmap.hpp"
#include "engine/color.hpp"
#include "engine/gui/aligned_pixels_deleter.hpp"
#include "engine/gui/gui.hpp"
#include "engine/log_function.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace engine::gui {

namespace {

constexpr std::uint32_t RED_AND_BLUE_MASK = 0xff00ff;

std::uint32_t mixed_colors(std::uint32_t first, std::uint32_t second, std::uint32_t weight) {
    auto const second_weight = weight + 1;
    auto const first_weight = weight ^ 0xff;
    auto const high = ((second >> 8) & RED_AND_BLUE_MASK) * second_weight + ((first >> 8) & RED_AND_BLUE_MASK) * first_weight;
    auto const low = (second & RED_AND_BLUE_MASK) * second_weight + (first & RED_AND_BLUE_MASK) * first_weight;
    return (high & 0xff00ff00) | ((low >> 8) & RED_AND_BLUE_MASK);
}

std::uint32_t gradient_weight(std::int32_t delta, float scale) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(scale * static_cast<float>(delta)));
}

std::uint32_t clamped_gradient_weight(std::int32_t delta, float scale) {
    auto weight = static_cast<std::int32_t>(scale * static_cast<float>(delta));
    weight = weight < 0xff ? weight : 0xff;
    weight = weight > 0 ? weight : 0;
    return static_cast<std::uint32_t>(weight);
}

std::uint32_t blended_with_alpha(std::uint32_t color, std::uint32_t alpha, std::uint32_t background) {
    auto const color_weight = alpha + 1;
    auto const background_weight = alpha ^ 0xff;
    auto const red_and_blue = color_weight * (color & RED_AND_BLUE_MASK) + (background & RED_AND_BLUE_MASK) * background_weight;
    auto const green = (color_weight * ((color >> 8) & 0xff) + ((background >> 8) & 0xff) * background_weight) & 0xff00;
    return ((red_and_blue >> 8) & RED_AND_BLUE_MASK) | (background & 0xff000000) | green;
}

std::uint32_t alpha_blended(std::uint32_t color, std::uint32_t destination) {
    auto const alpha = color >> 24;
    if (alpha == 0) {
        return destination;
    }
    auto const background = alpha == 0xff ? color : destination;
    return blended_with_alpha(color, alpha, background);
}

std::int32_t factor_weight(float value) {
    auto const truncated = static_cast<std::int32_t>(value);
    auto const limited = std::fmin(static_cast<float>(truncated), 255.0f);
    return truncated > 0 ? static_cast<std::int32_t>(limited) : 0;
}

std::uint32_t saturated_sum(std::uint32_t first, std::uint32_t second, std::uint32_t limit) {
    auto const sum = first + second;
    return sum < limit ? sum : limit;
}

std::uint32_t added_alpha(std::uint32_t color, std::uint32_t destination) {
    auto const sum = ((destination >> 8) & 0xff0000) + ((color >> 8) & 0xff0000);
    return sum > 0xff0000 ? 0xff000000 : sum << 8;
}

std::uint32_t modulated(std::uint32_t source, std::uint32_t color) {
    auto const red = (source & 0xff) * (color & 0xff);
    auto const green = ((source >> 8) & 0xff) * ((color >> 8) & 0xff);
    auto const blue = ((color >> 8) & 0xff00) * ((source >> 16) & 0xff);
    auto const alpha = ((color >> 8) & 0xff0000) * (source >> 24);
    return (alpha & 0xff000000) | ((red >> 8) & 0xffffff) | (blue & 0xff0000) | (green & 0xff00);
}

std::uint32_t modulated_blend(std::uint32_t source, std::uint32_t color, std::uint32_t destination) {
    auto const combined_alpha = (source >> 24) * (color >> 24);
    if (combined_alpha < 0x100) {
        return destination;
    }
    auto const red_and_blue = ((((color >> 8) & 0xff00) * ((source >> 16) & 0xff)) & 0xff0000) | (((source & 0xff) * (color & 0xff)) >> 8);
    auto const green = ((source >> 8) & 0xff) * ((color >> 8) & 0xff);
    auto const alpha = combined_alpha >> 8;
    auto const source_weight = alpha + 1;
    auto const destination_weight = alpha ^ 0xff;
    auto const blended_red_and_blue = red_and_blue * source_weight + (destination & RED_AND_BLUE_MASK) * destination_weight;
    auto const blended_green = (source_weight * (green >> 8) + ((destination >> 8) & 0xff) * destination_weight) & 0xff00;
    return (RED_AND_BLUE_MASK & (blended_red_and_blue >> 8)) | (destination & 0xff000000) | blended_green;
}

}

std::uint32_t blend_with_table(std::uint8_t const* table, std::uint32_t color, std::int32_t weight, std::uint32_t destination) {
    auto const color_alpha = color >> 24;
    auto const destination_alpha = destination >> 24;
    auto const unsigned_weight = static_cast<std::uint32_t>(weight);
    if (destination_alpha == 0) {
        auto const alpha = ((color_alpha * unsigned_weight + color_alpha) >> 8) & 0xff;
        return (color & 0x00ffffff) | (alpha << 24);
    }
    if (color_alpha == 0) {
        auto const alpha = ((destination_alpha * (0x100 - unsigned_weight)) >> 8) & 0xff;
        return (destination & 0x00ffffff) | (alpha << 24);
    }
    std::uint32_t color_share = 0;
    auto const alpha_difference = static_cast<std::int32_t>(color_alpha - destination_alpha);
    if (alpha_difference >= 0) {
        auto const scaled = static_cast<std::int32_t>(table[static_cast<std::uint32_t>(alpha_difference)] * unsigned_weight);
        auto const limited = scaled < 0xff ? scaled : 0xff;
        color_share = scaled == 0 ? 1 : static_cast<std::uint32_t>(limited) + 1;
    } else {
        auto const scaled = static_cast<std::int32_t>(table[static_cast<std::uint32_t>(-alpha_difference)] * (unsigned_weight ^ 0xff));
        auto const limited = scaled < 0xff ? scaled : 0xff;
        color_share = scaled == 0 ? 0x100 : 0x100 - static_cast<std::uint32_t>(limited);
    }
    auto const destination_share = 0x100 - color_share;
    auto const red = (color_share * (color & 0xff) + destination_share * (destination & 0xff)) >> 8;
    auto const green = color_share * ((color >> 8) & 0xff) + destination_share * ((destination >> 8) & 0xff);
    auto const blue = (color_share * ((color >> 16) & 0xff) + destination_share * ((destination >> 16) & 0xff)) << 8;
    auto const alpha = (((0x100 - unsigned_weight) * destination_alpha + (color_alpha * unsigned_weight + color_alpha)) >> 8) & 0xff;
    return (blue & 0xff0000) | (alpha << 24) | (green & 0xff00) | (red & 0xff);
}

std::uint32_t blend_glyph_color(std::uint32_t color, std::uint32_t coverage, std::uint32_t destination) {
    auto const alpha = coverage >> 24;
    if (alpha == 0) {
        return destination;
    }
    auto const background = alpha == 0xff ? color : destination;
    return mixed_colors(background, color, alpha);
}

void copy_pixel(std::uint32_t color, std::uint32_t* pixel) {
    *pixel = color;
}

void alpha_blend_pixel(std::uint32_t color, std::uint32_t* pixel) {
    *pixel = alpha_blended(color, *pixel);
}

void add_pixel(std::uint32_t color, std::uint32_t* pixel) {
    auto const destination = *pixel;
    auto const alpha = added_alpha(color, destination);
    auto const blue = saturated_sum(destination & 0xff0000, color & 0xff0000, 0xff0000);
    auto const red = saturated_sum(destination & 0xff, color & 0xff, 0xff);
    auto const green = saturated_sum(destination & 0xff00, color & 0xff00, 0xff00);
    *pixel = (red | green) | blue | alpha;
}

void copy_pixel_with_factor(std::uint32_t color, std::uint32_t* pixel, float factor) {
    auto const weight = factor_weight(factor * 255.0f);
    auto const destination = *pixel;
    if (weight == 0) {
        *pixel = destination;
        return;
    }
    if (weight == 0xff) {
        *pixel = color;
        return;
    }
    *pixel = blend_with_table(color_blend_table(), color, weight, destination);
}

void alpha_blend_pixel_with_factor(std::uint32_t color, std::uint32_t* pixel, float factor) {
    auto weight = static_cast<std::int32_t>(static_cast<float>(color >> 24) * factor);
    weight = weight < 0xff ? weight : 0xff;
    auto const alpha = static_cast<std::uint32_t>(weight > 0 ? weight : 0);
    auto const destination = *pixel;
    if ((alpha & 0xff) == 0) {
        *pixel = destination;
        return;
    }
    auto const opaque = (color & 0x00ffffff) | ((alpha & 0xff) << 24);
    auto const background = alpha == 0xff ? opaque : destination;
    *pixel = blended_with_alpha(color, alpha, background);
}

void add_pixel_with_factor(std::uint32_t color, std::uint32_t* pixel, float factor) {
    auto const red_scaled = static_cast<float>(color & 0xff) * factor;
    auto const red = static_cast<std::uint32_t>(factor_weight(red_scaled));
    auto const green_scaled = static_cast<float>((color >> 8) & 0xff) * factor;
    auto const green = static_cast<std::uint32_t>(factor_weight(green_scaled)) << 8;
    auto const blue_scaled = static_cast<float>((color >> 16) & 0xff) * factor;
    auto const blue = static_cast<std::uint32_t>(factor_weight(blue_scaled)) << 16;
    auto const destination = *pixel;
    auto const alpha = added_alpha(color, destination);
    auto const blended_blue = saturated_sum(destination & 0xff0000, blue, 0xff0000);
    auto const blended_green = saturated_sum(destination & 0xff00, green, 0xff00);
    auto const blended_red = saturated_sum(red, destination & 0xff, 0xff);
    *pixel = blended_red | blended_green | blended_blue | alpha;
}

GraphicsFunctions const& graphics_functions() {
    static constexpr GraphicsFunctions FUNCTIONS = {
        .copy_pixel = &copy_pixel,
        .alpha_blend_pixel = &alpha_blend_pixel,
        .add_pixel = &add_pixel,
        .copy_pixel_with_factor = &copy_pixel_with_factor,
        .alpha_blend_pixel_with_factor = &alpha_blend_pixel_with_factor,
        .add_pixel_with_factor = &add_pixel_with_factor,
    };
    return FUNCTIONS;
}

std::uint8_t const* color_blend_table() {
    static constexpr auto TABLE = [] {
        std::array<std::uint8_t, 256> values = {};
        for (std::size_t index = 0; index < values.size(); ++index) {
            auto const ratio = 256.0 / (256.0 - static_cast<double>(static_cast<std::int32_t>(index)));
            auto const rounded = ratio + (ratio >= 0.0 ? 0.5 : -0x1.ffffffffffffcp-2);
            auto const value = static_cast<std::uint32_t>(rounded);
            values[index] = static_cast<std::uint8_t>(value < 255 ? value : 255);
        }
        return values;
    }();
    return TABLE.data();
}

std::uint32_t Graphics::horizontal_gradient_color(std::int32_t x, std::int32_t) const {
    auto const weight = static_cast<std::int32_t>(gradient_weight(x - gradient_rect.x, gradient_horizontal_scale));
    if (weight <= 0) {
        return gradient_top_left;
    }
    if (static_cast<std::uint32_t>(weight) >= 0xff) {
        return gradient_top_right;
    }
    return mixed_colors(gradient_top_left, gradient_top_right, static_cast<std::uint32_t>(weight));
}

std::uint32_t Graphics::vertical_gradient_color(std::int32_t, std::int32_t y) const {
    auto const weight = static_cast<std::int32_t>(gradient_weight(y - gradient_rect.y, gradient_vertical_scale));
    if (weight <= 0) {
        return gradient_top_left;
    }
    if (static_cast<std::uint32_t>(weight) >= 0xff) {
        return gradient_bottom_left;
    }
    return mixed_colors(gradient_top_left, gradient_bottom_left, static_cast<std::uint32_t>(weight));
}

std::uint32_t Graphics::bilinear_gradient_color(std::int32_t x, std::int32_t y) const {
    auto const horizontal_weight = clamped_gradient_weight(x - gradient_rect.x, gradient_horizontal_scale);
    auto const vertical_weight = clamped_gradient_weight(y - gradient_rect.y, gradient_vertical_scale);
    auto const top = mixed_colors(gradient_top_left, gradient_top_right, horizontal_weight);
    auto const bottom = mixed_colors(gradient_bottom_left, gradient_bottom_right, horizontal_weight);
    return mixed_colors(top, bottom, vertical_weight);
}

void Graphics::draw_bitmap_region(std::int32_t x, std::int32_t y, Bitmap const* bitmap, std::int32_t source_x, std::int32_t source_y,
                                  std::int32_t region_width, std::int32_t region_height) {
    auto* const target = pixels.get();
    if (target == nullptr) {
        return;
    }
    auto const offset = translation();
    auto const destination_left = offset.x + x;
    auto const destination_right = destination_left + region_width;
    auto const destination_top = offset.y + y;
    auto const destination_bottom = destination_top + region_height;
    auto const skipped_columns = clip_left > destination_left ? clip_left - destination_left : 0;
    auto const left = clip_left > destination_left ? clip_left : destination_left;
    auto const top = clip_top > destination_top ? clip_top : destination_top;
    auto const right = destination_right < clip_right ? destination_right : clip_right;
    auto const bottom = destination_bottom < clip_bottom ? destination_bottom : clip_bottom;
    auto const columns = right - left;
    if (columns <= 0 || bottom <= top) {
        return;
    }
    auto const bitmap_width = bitmap->size.width;
    auto const first_row = static_cast<std::uint32_t>(bitmap->size.height) + static_cast<std::uint32_t>(std::min(clip_top, destination_top)) +
                           ~static_cast<std::uint32_t>(clip_top + source_y);
    auto const first_index = static_cast<std::uint32_t>(bitmap_width) * first_row + static_cast<std::uint32_t>(source_x + left) -
                             static_cast<std::uint32_t>(destination_left);
    auto const* const source = bitmap->pixels.get();
    switch (blend_mode) {
    case BlendMode::copy_keeping_alpha: {
        auto row_index = first_index;
        for (auto row = top; row != bottom; ++row) {
            auto index = row_index;
            for (auto column = static_cast<std::int64_t>(left); column != static_cast<std::int64_t>(right); ++column) {
                auto* destination = target + pixel_index(row, width, static_cast<std::int32_t>(column));
                auto const kept_alpha = static_cast<std::uint32_t>(PackedColor{.channels = *destination}.alpha());
                *destination = (source[static_cast<std::int32_t>(index)] & 0x00ffffff) | (kept_alpha << 24);
                ++index;
            }
            row_index -= static_cast<std::uint32_t>(bitmap_width);
        }
        return;
    }
    case BlendMode::alpha_blend: {
        auto row_index = first_index;
        for (auto row = top; row != bottom; ++row) {
            auto index = row_index;
            for (auto column = static_cast<std::int64_t>(left); column != static_cast<std::int64_t>(right); ++column) {
                auto const destination_index = pixel_index(row, width, static_cast<std::int32_t>(column));
                target[destination_index] = alpha_blended(source[static_cast<std::int32_t>(index)], target[destination_index]);
                ++index;
            }
            row_index -= static_cast<std::uint32_t>(bitmap_width);
        }
        return;
    }
    case BlendMode::modulate: {
        auto const modulation = color;
        auto row_index = first_index;
        for (auto row = top; row != bottom; ++row) {
            auto index = row_index;
            for (auto column = static_cast<std::int64_t>(left); column != static_cast<std::int64_t>(right); ++column) {
                auto const destination_index = pixel_index(row, width, static_cast<std::int32_t>(column));
                target[destination_index] = modulated(source[static_cast<std::int32_t>(index)], modulation);
                ++index;
            }
            row_index -= static_cast<std::uint32_t>(bitmap_width);
        }
        return;
    }
    case BlendMode::modulate_alpha_blend: {
        auto const modulation = color;
        auto row_index = first_index;
        for (auto row = top; row != bottom; ++row) {
            auto index = row_index;
            for (auto column = static_cast<std::int64_t>(left); column != static_cast<std::int64_t>(right); ++column) {
                auto const destination_index = pixel_index(row, width, static_cast<std::int32_t>(column));
                target[destination_index] = modulated_blend(source[static_cast<std::int32_t>(index)], modulation, target[destination_index]);
                ++index;
            }
            row_index -= static_cast<std::uint32_t>(bitmap_width);
        }
        return;
    }
    case BlendMode::inverted_modulate_alpha_blend: {
        auto const modulation = color;
        auto row_index = first_index;
        for (auto row = top; row != bottom; ++row) {
            auto index = row_index;
            for (auto column = left; column != right; ++column) {
                auto* const current_pixels = pixels.get();
                auto const destination_index = pixel_index(row, width, column);
                PackedColor inverted{.channels = source[static_cast<std::int32_t>(index)]};
                inverted.set_red(static_cast<std::uint8_t>(~inverted.channels & 0xff));
                inverted.set_green(static_cast<std::uint8_t>(((inverted.channels >> 8) & 0xff) ^ 0xff));
                inverted.set_blue(static_cast<std::uint8_t>(((inverted.channels >> 16) & 0xff) ^ 0xff));
                current_pixels[destination_index] = modulated_blend(inverted.channels, modulation, current_pixels[destination_index]);
                ++index;
            }
            row_index -= static_cast<std::uint32_t>(bitmap_width);
        }
        return;
    }
    default:
        break;
    }
    auto const column_offset = static_cast<std::int64_t>(skipped_columns + source_x);
    auto const byte_count = static_cast<std::size_t>(static_cast<std::int64_t>(columns) * 4);
    auto row_offset = static_cast<std::uint32_t>(bitmap_width) * first_row;
    for (auto row = static_cast<std::int64_t>(top); row != static_cast<std::int64_t>(bottom); ++row) {
        auto const* row_source = bitmap->pixels.get() + column_offset + static_cast<std::int32_t>(row_offset);
        auto* row_destination = pixels.get() +pixel_index(static_cast<std::int32_t>(row), width, left);
        std::memcpy(row_destination, row_source, byte_count);
        row_offset -= static_cast<std::uint32_t>(bitmap_width);
    }
}

void Graphics::draw_bitmap_scaled(std::int32_t x, std::int32_t y, std::int32_t target_width, std::int32_t target_height, bool repeats_horizontally,
                                  bool repeats_vertically, Bitmap const* bitmap, std::int32_t source_x, std::int32_t source_y,
                                  std::int32_t source_width, std::int32_t source_height) {
    if (bitmap == nullptr || pixels == nullptr) {
        return;
    }
    if ((source_x | source_y) < 0) {
        return;
    }
    auto const bitmap_width = bitmap->size.width;
    auto const bitmap_height = bitmap->size.height;
    if (!(source_width >= 1 && source_height >= 1 && source_width + source_x <= bitmap_width && source_height + source_y <= bitmap_height &&
          target_width >= 1 && target_height >= 1)) {
        return;
    }
    auto const offset = translation();
    auto const destination_left = offset.x + x;
    auto const destination_right = destination_left + target_width;
    auto const destination_top = offset.y + y;
    auto const destination_bottom = destination_top + target_height;
    auto const left = destination_left > clip_left ? destination_left : clip_left;
    auto const top = destination_top > clip_top ? destination_top : clip_top;
    auto const right = destination_right < clip_right ? destination_right : clip_right;
    auto const bottom = destination_bottom < clip_bottom ? destination_bottom : clip_bottom;
    if (right <= left || bottom <= top) {
        return;
    }
    auto const modulation = color;
    auto const horizontal_step = repeats_horizontally ? 1.0f : static_cast<float>(source_width) / static_cast<float>(target_width);
    auto const vertical_step = repeats_vertically ? 1.0f : static_cast<float>(source_height) / static_cast<float>(target_height);
    auto const last_row = bitmap_height - 1;
    auto const last_column = bitmap_width - 1;
    auto const* const source = bitmap->pixels.get();
    for (auto row = top; row != bottom; ++row) {
        auto const row_offset = row - destination_top;
        auto const scaled_row =
            repeats_vertically ? row_offset % source_height : static_cast<std::int32_t>(std::floor(vertical_step * static_cast<float>(row_offset)));
        auto const flipped_row = bitmap_height + ~(scaled_row + source_y);
        auto const limited_row = flipped_row < last_row ? flipped_row : last_row;
        auto const row_start = (flipped_row > 0 ? limited_row : 0) * bitmap_width;
        for (auto column = left; column != right; ++column) {
            auto const column_offset = column - destination_left;
            auto const scaled_column = repeats_horizontally ? column_offset % source_width
                                                            : static_cast<std::int32_t>(std::floor(horizontal_step * static_cast<float>(column_offset)));
            auto const shifted_column = scaled_column + source_x;
            auto const limited_column = shifted_column < last_column ? shifted_column : last_column;
            auto const source_column = shifted_column > 0 ? limited_column : 0;
            auto const destination_index = pixel_index(row, width, column);
            auto const value = source[source_column + row_start];
            switch (blend_mode) {
            case BlendMode::copy_keeping_alpha: {
                auto* destination = pixels.get() + destination_index;
                auto const kept_alpha = static_cast<std::uint32_t>(PackedColor{.channels = *destination}.alpha());
                *destination = (value & 0x00ffffff) | (kept_alpha << 24);
                break;
            }
            case BlendMode::alpha_blend:
                pixels[destination_index] = alpha_blended(value, pixels[destination_index]);
                break;
            case BlendMode::modulate:
                log_leveled(LogLevel::warning, "%s\n", "not implemented1");
                break;
            case BlendMode::modulate_alpha_blend:
                pixels[destination_index] = modulated_blend(value, modulation, pixels[destination_index]);
                break;
            case BlendMode::inverted_modulate_alpha_blend:
                log_leveled(LogLevel::warning, "%s\n", "not implemented2");
                break;
            default:
                pixels[destination_index] = value;
                break;
            }
        }
    }
}

}
