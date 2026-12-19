#include "engine/bitmap_conversion.hpp"

#include "engine/allege.hpp"
#include "engine/value_noise.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace engine::BitmapConversion {

namespace {

constexpr float HALF = 0.5f;
constexpr float QUARTER = 0.25f;
constexpr float ONE = 1.0f;
constexpr std::uint32_t LAST_TABLE_INDEX = 0xc43;
constexpr std::size_t CHANNELS = 4;
constexpr std::size_t COLOR_CHANNELS = 3;
constexpr std::size_t ALPHA_CHANNEL = 3;

float const inverse_255 = 0.003921569f;
float const inverse_510 = 0.0019607844f;
float const inverse_1020 = 0.0009803922f;
float const negative_rounding_bias = -0.49999988f;
float const lowest_threshold = 0.001f;
float const highest_threshold = 0.999f;

char const* const unsupported_scale_mode = "unsupported scale mode";

float byte_value(std::uint8_t value) {
    return static_cast<float>(value);
}

void convert_box(std::uint8_t const* source, std::uint32_t row_bytes, float* destination, std::int32_t destination_width,
                 std::int32_t destination_height, bool srgb) {
    if (destination_height == 0 || destination_width == 0) {
        return;
    }
    auto const& table = srgb_to_linear_table();
    auto const columns = static_cast<std::uint32_t>(destination_width);
    auto const rows = static_cast<std::uint32_t>(destination_height);
    for (std::uint32_t row = 0; row != rows; ++row) {
        auto const* upper = source + row_bytes * (row << 1);
        auto const* lower = source + row_bytes * ((row << 1) | 1);
        auto* target = destination + columns * 4 * row;
        for (std::uint32_t column = 0; column != columns; ++column) {
            auto const* first = upper + column * 8;
            auto const* second = lower + column * 8;
            auto* output = target + column * 4;
            for (std::size_t channel = 0; channel < COLOR_CHANNELS; ++channel) {
                if (srgb) {
                    output[channel] =
                        (((table[first[channel]] + table[first[channel + 4]]) + table[second[channel]]) + table[second[channel + 4]]) * QUARTER;
                } else {
                    output[channel] = (((byte_value(first[channel]) + byte_value(first[channel + 4])) + byte_value(second[channel])) +
                                       byte_value(second[channel + 4])) *
                                      inverse_1020;
                }
            }
            output[ALPHA_CHANNEL] = (((byte_value(first[ALPHA_CHANNEL]) + byte_value(first[ALPHA_CHANNEL + 4])) + byte_value(second[ALPHA_CHANNEL])) +
                                     byte_value(second[ALPHA_CHANNEL + 4])) *
                                    inverse_1020;
        }
    }
}

void convert_horizontal(std::uint8_t const* source, std::uint32_t row_bytes, std::int32_t height, float* destination, std::int32_t destination_width,
                        bool srgb) {
    if (height == 0 || destination_width == 0) {
        return;
    }
    auto const& table = srgb_to_linear_table();
    auto const columns = static_cast<std::uint32_t>(destination_width);
    auto const rows = static_cast<std::uint32_t>(height);
    for (std::uint32_t row = 0; row != rows; ++row) {
        auto const* line = source + row_bytes * row;
        auto* target = destination + columns * 4 * row;
        for (std::uint32_t column = 0; column != columns; ++column) {
            auto const* pixel = line + column * 8;
            auto* output = target + column * 4;
            for (std::size_t channel = 0; channel < COLOR_CHANNELS; ++channel) {
                if (srgb) {
                    output[channel] = (table[pixel[channel]] + table[pixel[channel + 4]]) * HALF;
                } else {
                    output[channel] = (byte_value(pixel[channel]) + byte_value(pixel[channel + 4])) * inverse_510;
                }
            }
            output[ALPHA_CHANNEL] = (byte_value(pixel[ALPHA_CHANNEL]) + byte_value(pixel[ALPHA_CHANNEL + 4])) * inverse_510;
        }
    }
}

void convert_vertical(std::uint8_t const* source, std::uint32_t row_bytes, std::int32_t width, float* destination, std::int32_t destination_height,
                      bool srgb) {
    if (destination_height == 0 || width == 0) {
        return;
    }
    auto const& table = srgb_to_linear_table();
    auto const columns = static_cast<std::uint32_t>(width);
    auto const rows = static_cast<std::uint32_t>(destination_height);
    for (std::uint32_t row = 0; row != rows; ++row) {
        auto const* upper = source + row_bytes * (row << 1);
        auto const* lower = source + row_bytes * ((row << 1) | 1);
        auto* target = destination + columns * 4 * row;
        for (std::uint32_t column = 0; column != columns; ++column) {
            auto const* first = upper + column * 4;
            auto const* second = lower + column * 4;
            auto* output = target + column * 4;
            for (std::size_t channel = 0; channel < COLOR_CHANNELS; ++channel) {
                if (srgb) {
                    output[channel] = (table[first[channel]] + table[second[channel]]) * HALF;
                } else {
                    output[channel] = (byte_value(first[channel]) + byte_value(second[channel])) * inverse_510;
                }
            }
            output[ALPHA_CHANNEL] = (byte_value(first[ALPHA_CHANNEL]) + byte_value(second[ALPHA_CHANNEL])) * inverse_510;
        }
    }
}

void convert_copy(std::uint8_t const* source, std::uint32_t row_bytes, std::int32_t width, std::int32_t height, float* destination, bool srgb) {
    if (height == 0 || width == 0) {
        return;
    }
    auto const& table = srgb_to_linear_table();
    auto const columns = static_cast<std::uint32_t>(width);
    auto const rows = static_cast<std::uint32_t>(height);
    for (std::uint32_t row = 0; row != rows; ++row) {
        auto const* line = source + row_bytes * row;
        auto* target = destination + columns * 4 * row;
        for (std::uint32_t column = 0; column != columns; ++column) {
            auto const* pixel = line + column * 4;
            auto* output = target + column * 4;
            for (std::size_t channel = 0; channel < COLOR_CHANNELS; ++channel) {
                if (srgb) {
                    output[channel] = table[pixel[channel]];
                } else {
                    output[channel] = byte_value(pixel[channel]) * inverse_255;
                }
            }
            output[ALPHA_CHANNEL] = byte_value(pixel[ALPHA_CHANNEL]) * inverse_255;
        }
    }
}


template <typename AlphaConversion>
void pack_float_pixels(std::int32_t width, std::int32_t height, float const* source, std::uint8_t* destination, std::int32_t pitch, bool srgb,
                       AlphaConversion convert_alpha) {
    if (!(height > 0 && width > 0)) {
        return;
    }
    auto const source_row = static_cast<std::uint32_t>(width) * 4;
    auto const destination_row = static_cast<std::uint32_t>(pitch) * 4;
    std::uint32_t source_offset = 0;
    std::uint32_t destination_offset = 0;
    for (std::int32_t row = 0; row < height; ++row) {
        for (std::uint32_t column = 0; column < static_cast<std::uint32_t>(width); ++column) {
            auto const* pixel = source + static_cast<std::int32_t>(source_offset + column * 4);
            auto* output = destination + static_cast<std::int32_t>(destination_offset + column * 4);
            for (std::size_t channel = 0; channel < COLOR_CHANNELS; ++channel) {
                output[channel] = srgb ? linear_to_srgb_byte(pixel[channel]) : unit_to_byte(pixel[channel]);
            }
            output[ALPHA_CHANNEL] = convert_alpha(pixel[ALPHA_CHANNEL]);
        }
        source_offset = source_offset + source_row;
        destination_offset = destination_offset + destination_row;
    }
}

float alpha_coverage(std::int32_t width, std::int32_t height, float const* source, float threshold) {
    if (width == 0 || height == 0) {
        return 0.0f;
    }
    std::uint64_t count = 0;
    if (width >= 1 && height >= 1) {
        auto const row_values = static_cast<std::uint32_t>(width) * 4;
        std::uint32_t row_offset = 0;
        for (std::int32_t row = 0; row < height; ++row) {
            for (std::uint32_t column = 0; column < static_cast<std::uint32_t>(width); ++column) {
                if (source[static_cast<std::int32_t>(row_offset + column * 4) + ALPHA_CHANNEL] >= threshold) {
                    count = count + 1;
                }
            }
            row_offset = row_offset + row_values;
        }
    }
    auto const area = static_cast<std::int32_t>(static_cast<std::uint32_t>(height) * static_cast<std::uint32_t>(width));
    return static_cast<float>(static_cast<double>(count) / static_cast<double>(area));
}

float alpha_test_threshold(std::int32_t width, std::int32_t height, float const* source, float target_coverage) {
    auto lower = lowest_threshold;
    auto upper = highest_threshold;
    auto middle = HALF;
    for (std::int32_t iteration = 0;; ++iteration) {
        auto const current = middle;
        auto const covered = alpha_coverage(width, height, source, current);
        if (covered > target_coverage) {
            middle = (current + upper) * HALF;
            if (!(current < upper)) {
                return middle;
            }
            lower = current;
        } else if (!(covered < target_coverage)) {
            return current;
        } else {
            middle = (lower + current) * HALF;
            if (!(lower < current)) {
                return middle;
            }
            upper = current;
        }
        if (iteration >= 15) {
            return middle;
        }
    }
}

}

std::uint8_t linear_to_srgb_byte(float value) {
    if (!(value > 0.0f)) {
        return 0;
    }
    if (!(value < ONE)) {
        return UINT8_MAX;
    }
    auto const index = static_cast<std::uint32_t>(std::nearbyint(value * 3140.0f));
    if (index == 0) {
        return 0;
    }
    if (index <= LAST_TABLE_INDEX) {
        return linear_to_srgb_table()[index];
    }
    return UINT8_MAX;
}

std::uint8_t unit_to_byte(float value) {
    auto const scaled = value * 255.0f;
    auto const bias = !(scaled >= 0.0f) ? negative_rounding_bias : HALF;
    auto const biased = scaled + bias;
    auto const rounded = static_cast<std::int32_t>(biased);
    auto const upper_clamped = rounded < UINT8_MAX ? rounded : UINT8_MAX;
    return static_cast<std::uint8_t>(upper_clamped > 0 ? upper_clamped : 0);
}

void convert_8888_to_float_scaled(std::uint8_t const* source, std::int32_t width, std::int32_t height, std::int32_t pitch, float* destination,
                                  std::int32_t destination_width, std::int32_t destination_height, bool srgb) {
    auto const source_pitch = pitch == 0 ? width : pitch;
    auto const row_bytes = static_cast<std::uint32_t>(source_pitch) * 4;
    auto const half_width = width / 2;
    auto const half_height = height / 2;
    if (half_width == destination_width && half_height == destination_height) {
        convert_box(source, row_bytes, destination, destination_width, destination_height, srgb);
        return;
    }
    if (half_width == destination_width && destination_height == height) {
        convert_horizontal(source, row_bytes, height, destination, destination_width, srgb);
        return;
    }
    if (destination_width == width && half_height == destination_height) {
        convert_vertical(source, row_bytes, width, destination, destination_height, srgb);
        return;
    }
    if (destination_width == width && destination_height == height) {
        convert_copy(source, row_bytes, width, height, destination, srgb);
        return;
    }
    Tools::intern_error(unsupported_scale_mode);
}

void convert_8888_to_float(std::uint8_t const* source, std::int32_t width, std::int32_t height, std::int32_t pitch, float* destination, bool srgb) {
    convert_8888_to_float_scaled(source, width, height, pitch, destination, width, height, srgb);
}

void halve_float(std::int32_t width, std::int32_t height, float const* source, std::int32_t destination_width, std::int32_t destination_height,
                 float* destination) {
    auto const half_width = width / 2;
    auto const half_height = height / 2;
    if (half_width == destination_width && half_height == destination_height) {
        if (destination_height < 1 || destination_width < 1) {
            return;
        }
        auto const two_rows = static_cast<std::int64_t>(width) * 8;
        auto const one_row = static_cast<std::int64_t>(width) * 4;
        auto* output = destination;
        std::int32_t row = 0;
        do {
            auto const* upper = source + two_rows * row;
            auto const* lower = upper + one_row;
            for (std::int32_t column = 0; column < destination_width; ++column) {
                for (std::size_t channel = 0; channel < CHANNELS; ++channel) {
                    output[channel] = (((upper[channel] + upper[channel + 4]) + lower[channel]) + lower[channel + 4]) * QUARTER;
                }
                upper = upper + 8;
                lower = lower + 8;
                output = output + 4;
            }
            row = row + 1;
        } while (row != destination_height);
        return;
    }
    if (half_width == destination_width && destination_height == height) {
        if (height < 1 || destination_width < 1) {
            return;
        }
        auto const source_row = static_cast<std::uint32_t>(width) * 4;
        auto const destination_row = static_cast<std::uint32_t>(destination_width) * 4;
        for (std::uint32_t row = 0; row != static_cast<std::uint32_t>(height); ++row) {
            auto const* line = source + static_cast<std::int32_t>(source_row * row);
            auto* output = destination + static_cast<std::int32_t>(destination_row * row);
            for (std::uint32_t column = 0; column != static_cast<std::uint32_t>(destination_width); ++column) {
                auto const* pixel = line + column * 8;
                for (std::size_t channel = 0; channel < CHANNELS; ++channel) {
                    output[column * 4 + channel] = (pixel[channel] + pixel[channel + 4]) * HALF;
                }
            }
        }
        return;
    }
    if (destination_width == width && half_height == destination_height) {
        if (destination_height < 1 || width < 1) {
            return;
        }
        auto const destination_row = static_cast<std::uint32_t>(width) * 4;
        auto const source_rows = static_cast<std::uint32_t>(width) * 8;
        std::uint32_t upper_offset = 0;
        std::uint32_t lower_offset = destination_row;
        std::uint32_t output_offset = 0;
        for (std::uint32_t row = 0; row != static_cast<std::uint32_t>(destination_height); ++row) {
            auto const* upper = source + static_cast<std::int32_t>(upper_offset);
            auto const* lower = source + static_cast<std::int32_t>(lower_offset);
            auto* output = destination + static_cast<std::int32_t>(output_offset);
            for (std::uint32_t column = 0; column != static_cast<std::uint32_t>(width); ++column) {
                for (std::size_t channel = 0; channel < CHANNELS; ++channel) {
                    output[column * 4 + channel] = (upper[column * 4 + channel] + lower[column * 4 + channel]) * HALF;
                }
            }
            output_offset = output_offset + destination_row;
            upper_offset = upper_offset + source_rows;
            lower_offset = lower_offset + source_rows;
        }
        return;
    }
    if (destination_width == width && destination_height == height) {
        if (destination != source) {
            auto const values = width * height * 4;
            std::memcpy(destination, source, static_cast<std::size_t>(static_cast<std::int64_t>(values) * 4));
        }
        return;
    }
    Tools::intern_error(unsupported_scale_mode);
}

void convert_float_to_8888(std::int32_t width, std::int32_t height, float const* source, std::uint8_t* destination, std::int32_t pitch, bool srgb) {
    pack_float_pixels(width, height, source, destination, pitch, srgb, [](float alpha) {
        return unit_to_byte(alpha);
    });
}

void convert_float_to_8888_alpha_tested(std::int32_t width, std::int32_t height, float const* source, std::uint8_t* destination, std::int32_t pitch,
                                        bool srgb, float target_coverage) {
    auto const threshold = alpha_test_threshold(width, height, source, target_coverage);
    pack_float_pixels(width, height, source, destination, pitch, srgb, [threshold](float alpha) {
        return alpha >= threshold ? UINT8_MAX : std::uint8_t{0};
    });
}

float coverage(std::uint8_t const* data, std::int32_t width, std::int32_t height, std::int32_t row_stride, std::int32_t pixel_stride,
               std::int32_t offset, std::uint8_t threshold) {
    if (width == 0 || height == 0) {
        return 0.0f;
    }
    std::uint64_t count = 0;
    if (height >= 1 && width >= 1) {
        auto row_offset = static_cast<std::uint32_t>(offset);
        for (std::int32_t row = 0; row < height; ++row) {
            auto index = row_offset;
            for (std::int32_t column = 0; column < width; ++column) {
                if (data[static_cast<std::int32_t>(index)] >= threshold) {
                    count = count + 1;
                }
                index = index + static_cast<std::uint32_t>(pixel_stride);
            }
            row_offset = row_offset + static_cast<std::uint32_t>(row_stride);
        }
    }
    auto const area = static_cast<std::int32_t>(static_cast<std::uint32_t>(height) * static_cast<std::uint32_t>(width));
    return static_cast<float>(static_cast<double>(count) / static_cast<double>(area));
}

void dither_alpha(std::int32_t width, std::int32_t height, float* pixels, std::int32_t level) {
    auto scale = inverse_510;
    if (level >= 1) {
        auto remaining = level;
        do {
            scale = scale * HALF;
            remaining = remaining - 1;
        } while (remaining != 0);
    }
    if (height < 1 || width < 1) {
        return;
    }
    auto const level_value = static_cast<float>(level);
    auto* alpha = pixels + ALPHA_CHANNEL;
    auto const row_values = static_cast<std::uint32_t>(width) * 4;
    std::uint32_t row_pixel = 0;
    std::uint32_t row_value = 0;
    for (std::uint32_t row = 0; row != static_cast<std::uint32_t>(height); ++row) {
        auto pixel_index = row_pixel;
        auto value_index = row_value;
        for (std::uint32_t column = 0; column != static_cast<std::uint32_t>(width); ++column) {
            auto const value = alpha[static_cast<std::int32_t>(value_index)];
            if (value > 0.0f && value < ONE) {
                auto const noise = value_noise(static_cast<float>(static_cast<std::int32_t>(pixel_index)) * 0.7f, level_value);
                alpha[static_cast<std::int32_t>(value_index)] = noise * scale + alpha[static_cast<std::int32_t>(value_index)];
            }
            value_index = value_index + 4;
            pixel_index = pixel_index + 1;
        }
        row_value = row_value + row_values;
        row_pixel = row_pixel + static_cast<std::uint32_t>(width);
    }
}

std::array<float, 256>& srgb_to_linear_table() {
    static std::array<float, 256> table = {};
    return table;
}

std::array<std::uint8_t, LINEAR_TO_SRGB_TABLE_SIZE>& linear_to_srgb_table() {
    static std::array<std::uint8_t, LINEAR_TO_SRGB_TABLE_SIZE> table = {};
    return table;
}

}
