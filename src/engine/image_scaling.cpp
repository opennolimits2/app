#include "engine/bitmap_conversion.hpp"
#include "engine/color.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/parallel.hpp"
#include "engine/parallel_options.hpp"
#include "engine/texture_creation.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>

namespace engine::GraphTools {

namespace {

constexpr float ROUNDING_BIAS_NEGATIVE = -0.49999988f;
constexpr float ROUNDING_BIAS_POSITIVE = 0.5f;
constexpr std::uint32_t SRGB_TABLE_LAST_INDEX = 0xc43;

std::uint8_t linear_to_srgb_byte(float value) {
    if (!(value > 0.0f)) {
        return 0;
    }
    if (value >= 1.0f) {
        return 255;
    }
    auto const index = static_cast<std::uint32_t>(std::nearbyint(value * 3140.0f));
    if (index == 0) {
        return 0;
    }
    if (index > SRGB_TABLE_LAST_INDEX) {
        return 255;
    }
    return BitmapConversion::linear_to_srgb_table()[index];
}

std::uint8_t rounded_clamped_byte(float value) {
    auto const biased = value + (value < 0.0f ? ROUNDING_BIAS_NEGATIVE : ROUNDING_BIAS_POSITIVE);
    auto result = static_cast<std::int32_t>(biased);
    result = result < 255 ? result : 255;
    result = result > 0 ? result : 0;
    return static_cast<std::uint8_t>(result);
}

std::uint8_t area_average_byte(float value) {
    if (value >= 254.5f) {
        return 255;
    }
    if (value < ROUNDING_BIAS_POSITIVE) {
        return 0;
    }
    auto const biased = value + (value < 0.0f ? ROUNDING_BIAS_NEGATIVE : ROUNDING_BIAS_POSITIVE);
    return static_cast<std::uint8_t>(static_cast<std::int32_t>(biased));
}

float bilinear(float top_left, float top_right, float bottom_left, float bottom_right, float fraction_x, float complement_x, float fraction_y,
               float complement_y) {
    auto const top = top_left * complement_x + fraction_x * top_right;
    auto const bottom = bottom_left * complement_x + fraction_x * bottom_right;
    return top * complement_y + fraction_y * bottom;
}

void upscale(std::uint32_t source_width, std::uint32_t source_height, std::uint32_t source_pitch, std::uint32_t const* source,
             std::uint32_t destination_width, std::uint32_t destination_height, std::uint32_t destination_pitch, std::uint32_t* destination,
             bool srgb) {
    auto const ratio_x = static_cast<float>(source_width - 1) / static_cast<float>(destination_width - 1);
    auto const ratio_y = static_cast<float>(source_height - 1) / static_cast<float>(destination_height - 1);
    auto const& to_linear = BitmapConversion::srgb_to_linear_table();
    std::uint64_t destination_row = 0;
    for (std::uint32_t row = 0; row != destination_height; ++row) {
        auto const row_float = static_cast<float>(row);
        auto const scaled_y = ratio_y * row_float;
        auto const top_index = static_cast<std::uint32_t>(scaled_y);
        auto const bottom_index = top_index + 1 >= source_height ? source_height - 1 : top_index + 1;
        auto const fraction_y = row_float * ratio_y - static_cast<float>(static_cast<std::uint32_t>(scaled_y));
        auto const top_offset = source_pitch * top_index;
        auto const bottom_offset = bottom_index * source_pitch;
        auto const complement_y = 1.0f - fraction_y;
        for (std::uint64_t column = 0; column != destination_width; ++column) {
            auto const column_float = static_cast<float>(static_cast<std::uint32_t>(column));
            auto const scaled_x = ratio_x * column_float;
            auto const left_index = static_cast<std::uint32_t>(scaled_x);
            auto const right_index = left_index + 1 >= source_width ? source_width - 1 : left_index + 1;
            auto const fraction_x = column_float * ratio_x - static_cast<float>(static_cast<std::uint32_t>(scaled_x));
            auto const complement_x = 1.0f - fraction_x;
            PackedColor const top_left{.channels = source[top_offset + left_index]};
            PackedColor const top_right{.channels = source[top_offset + right_index]};
            PackedColor const bottom_left{.channels = source[bottom_offset + left_index]};
            PackedColor const bottom_right{.channels = source[bottom_offset + right_index]};
            PackedColor output;
            for (std::size_t channel = 0; channel < 3; ++channel) {
                if (srgb) {
                    auto const value = bilinear(to_linear[top_left.channel(channel)], to_linear[top_right.channel(channel)],
                                                to_linear[bottom_left.channel(channel)], to_linear[bottom_right.channel(channel)], fraction_x,
                                                complement_x, fraction_y, complement_y);
                    output.set_channel(channel, linear_to_srgb_byte(value));
                } else {
                    auto const value = bilinear(static_cast<float>(top_left.channel(channel)), static_cast<float>(top_right.channel(channel)),
                                                static_cast<float>(bottom_left.channel(channel)), static_cast<float>(bottom_right.channel(channel)),
                                                fraction_x, complement_x, fraction_y, complement_y);
                    output.set_channel(channel, rounded_clamped_byte(value));
                }
            }
            auto const alpha = bilinear(static_cast<float>(top_left.alpha()), static_cast<float>(top_right.alpha()),
                                        static_cast<float>(bottom_left.alpha()), static_cast<float>(bottom_right.alpha()), fraction_x, complement_x,
                                        fraction_y, complement_y);
            output.set_alpha(rounded_clamped_byte(alpha));
            destination[static_cast<std::uint32_t>(destination_row + column)] = output.channels;
        }
        destination_row += destination_pitch;
    }
}

struct AreaAverageTask {
    float ratio_x = 0.0f;
    float ratio_y = 0.0f;
    std::uint32_t destination_height = 0;
    std::uint32_t source_height = 0;
    std::uint32_t destination_pitch = 0;
    std::uint32_t source_width = 0;
    std::uint32_t destination_width = 0;
    std::uint32_t* destination = nullptr;
    std::uint32_t const* source = nullptr;
    bool srgb = false;
    std::uint32_t source_pitch = 0;

    void average_rows(std::int32_t first, std::int32_t last) const;
};

void AreaAverageTask::average_rows(std::int32_t first, std::int32_t last) const {
    auto const& to_linear = BitmapConversion::srgb_to_linear_table();
    for (auto y = first; y < last; ++y) {
        auto const y_float = static_cast<float>(y);
        auto const scaled_y = ratio_y * y_float;
        auto const first_row = static_cast<std::uint32_t>(scaled_y);
        std::uint32_t last_row = 0;
        auto first_row_weight = 1.0f;
        auto last_row_weight = 1.0f;
        if (destination_height <= source_height) {
            auto const next_y = static_cast<float>(y + 1);
            last_row = static_cast<std::uint32_t>(std::ceil(ratio_y * next_y) + -1.0f);
            auto const fraction = ratio_y - std::floor(ratio_y);
            if (fraction != 0.0f) {
                first_row_weight = 1.0f - (y_float * ratio_y - static_cast<float>(first_row));
                last_row_weight = next_y * ratio_y - static_cast<float>(last_row);
            }
        } else {
            last_row = first_row + 1;
        }
        last_row = last_row < source_height ? last_row : source_height - 1;
        if (destination_width == 0) {
            continue;
        }
        auto const destination_row = destination_pitch * static_cast<std::uint32_t>(y);
        for (std::uint64_t x = 0; x < destination_width; ++x) {
            auto const x_float = static_cast<float>(static_cast<std::uint32_t>(x));
            auto const scaled_x = ratio_x * x_float;
            auto const first_column = static_cast<std::uint32_t>(scaled_x);
            std::uint32_t last_column = 0;
            auto first_column_weight = 1.0f;
            auto last_column_weight = 1.0f;
            if (destination_width <= source_width) {
                auto const next_x = static_cast<float>(static_cast<std::uint32_t>(x) + 1);
                last_column = static_cast<std::uint32_t>(std::ceil(ratio_x * next_x)) - 1;
                auto const fraction = ratio_x - std::floor(ratio_x);
                if (fraction != 0.0f) {
                    first_column_weight = 1.0f - (x_float * ratio_x - static_cast<float>(first_column));
                    last_column_weight = next_x * ratio_x - static_cast<float>(last_column);
                }
            } else {
                last_column = first_column + 1;
            }
            last_column = last_column < source_width ? last_column : source_width - 1;
            auto red = 0.0f;
            auto green = 0.0f;
            auto blue = 0.0f;
            auto alpha = 0.0f;
            auto sum = 0.0f;
            if (last_row >= first_row && last_column >= first_column) {
                auto row_offset = first_row * source_pitch;
                for (auto row = first_row; row <= last_row; ++row) {
                    auto const row_weight = row == first_row ? first_row_weight : (row == last_row ? last_row_weight : 1.0f);
                    auto const base = first_column + row_offset;
                    for (std::uint32_t column = 0; first_column + column <= last_column; ++column) {
                        auto column_weight = column == last_column - first_column ? last_column_weight : 1.0f;
                        column_weight = column == 0 ? first_column_weight : column_weight;
                        auto const weight = row_weight * column_weight;
                        PackedColor const pixel{.channels = source[base + column]};
                        if (srgb) {
                            red = weight * to_linear[pixel.red()] + red;
                            green = weight * to_linear[pixel.green()] + green;
                            blue = weight * to_linear[pixel.blue()] + blue;
                        } else {
                            red = weight * static_cast<float>(pixel.red()) + red;
                            green = weight * static_cast<float>(pixel.green()) + green;
                            blue = weight * static_cast<float>(pixel.blue()) + blue;
                        }
                        sum = sum + weight;
                        alpha = weight * static_cast<float>(pixel.alpha()) + alpha;
                    }
                    row_offset += source_pitch;
                }
            }
            auto const reciprocal = 1.0f / sum;
            auto const normalization = sum > 1e-4f ? reciprocal : 1.0f;
            PackedColor output;
            if (srgb) {
                output.set_red(linear_to_srgb_byte(red * normalization));
                output.set_green(linear_to_srgb_byte(green * normalization));
                output.set_blue(linear_to_srgb_byte(blue * normalization));
            } else {
                output.set_red(area_average_byte(red * normalization));
                output.set_green(area_average_byte(green * normalization));
                output.set_blue(area_average_byte(blue * normalization));
            }
            output.set_alpha(area_average_byte(alpha * normalization));
            destination[destination_row + static_cast<std::uint32_t>(x)] = output.channels;
        }
    }
}

}

void scale_image(std::uint32_t source_width, std::uint32_t source_height, std::int32_t source_pitch, std::uint32_t const* source,
                 std::uint32_t destination_width, std::uint32_t destination_height, std::int32_t destination_pitch, std::uint32_t* destination, bool,
                 bool srgb, bool parallel) {
    if (source_width == 0 || source_height == 0 || destination_width == 0 || destination_height == 0) {
        return;
    }
    auto const effective_source_pitch = source_pitch == 0 ? source_width : static_cast<std::uint32_t>(source_pitch);
    auto const effective_destination_pitch = destination_pitch == 0 ? destination_width : static_cast<std::uint32_t>(destination_pitch);
    if (source_width == destination_width && source_height == destination_height) {
        std::uint32_t destination_offset = 0;
        std::uint32_t source_offset = 0;
        for (std::uint64_t row = source_height; row != 0; --row) {
            std::copy_n(source + source_offset, source_width, destination + destination_offset);
            source_offset += effective_source_pitch;
            destination_offset += effective_destination_pitch;
        }
        return;
    }
    if (destination_width >= source_width && destination_height >= source_height) {
        upscale(source_width, source_height, effective_source_pitch, source, destination_width, destination_height, effective_destination_pitch,
                destination, srgb);
        return;
    }
    auto const larger_x = destination_width > source_width ? 1u : 0u;
    auto const larger_y = destination_height > source_height ? 1u : 0u;
    AreaAverageTask task;
    task.ratio_x = static_cast<float>(source_width - larger_x) / static_cast<float>(destination_width - larger_x);
    task.ratio_y = static_cast<float>(source_height - larger_y) / static_cast<float>(destination_height - larger_y);
    task.destination_height = destination_height;
    task.source_height = source_height;
    task.destination_pitch = effective_destination_pitch;
    task.source_width = source_width;
    task.destination_width = destination_width;
    task.destination = destination;
    task.source = source;
    task.srgb = srgb;
    task.source_pitch = effective_source_pitch;
    ParallelOptions const options = {.thread_count = parallel ? AUTOMATIC_THREAD_COUNT : SERIAL_THREAD_COUNT, .priority = parallel_priority()};
    auto const dispatches_with_priority = default_dispatches_with_priority;
    ParallelRangeBody const body = [task](std::int32_t first, std::int32_t last) { task.average_rows(first, last); };
    auto const height = static_cast<std::int32_t>(destination_height);
    if (!dispatches_with_priority) {
        options.parallel_for(0, height, body);
        return;
    }
    auto const chunk = static_cast<std::int32_t>(
        std::ceil(static_cast<float>(destination_height) / (static_cast<float>(options.thread_count) * 4.3f)));
    options.parallel_for_chunked(0, height, chunk, body);
}

}
