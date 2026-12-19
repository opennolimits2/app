#include "engine/float_image_scaling.hpp"

#include "engine/parallel.hpp"
#include "engine/parallel_options.hpp"
#include "engine/scalar_math.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace engine {

namespace {

constexpr std::int32_t SINGLE_THREAD_COUNT = 1;
constexpr std::size_t CHANNELS = 4;

struct ScaleParameters {
    float scale_x;
    float scale_y;
    std::uint32_t source_height;
    std::uint32_t destination_height;
    std::uint32_t source_width;
    std::uint32_t destination_width;
    bool exact_x;
    bool exact_y;
};

struct ScaleSpan {
    std::uint32_t start;
    std::uint32_t end;
    float first_weight;
    float last_weight;
};

ScaleSpan row_span(ScaleParameters const& parameters, std::uint32_t row) {
    auto const start = saturating_unsigned_truncation(parameters.scale_y * static_cast<float>(row));
    std::uint32_t end = 0;
    auto first_weight = 1.0f;
    auto last_weight = 1.0f;
    if (parameters.destination_height > parameters.source_height) {
        end = start + 1;
    } else {
        auto const next_row_float = static_cast<float>(row + 1);
        end = saturating_unsigned_truncation(std::ceil(parameters.scale_y * next_row_float) + -1.0f);
        if (!parameters.exact_y) {
            first_weight = 1.0f - (static_cast<float>(row) * parameters.scale_y - static_cast<float>(start));
            last_weight = next_row_float * parameters.scale_y - static_cast<float>(end);
        }
    }
    return {.start = start,
            .end = end < parameters.source_height ? end : parameters.source_height - 1,
            .first_weight = first_weight,
            .last_weight = last_weight};
}

ScaleSpan column_span(ScaleParameters const& parameters, std::uint32_t column) {
    auto const start = saturating_unsigned_truncation(parameters.scale_x * static_cast<float>(column));
    std::uint32_t end = 0;
    auto first_weight = 1.0f;
    auto last_weight = 1.0f;
    if (parameters.destination_width > parameters.source_width) {
        end = start + 1;
    } else {
        auto const next_column_float = static_cast<float>(column + 1);
        end = saturating_unsigned_truncation(std::ceil(parameters.scale_x * next_column_float)) - 1;
        if (!parameters.exact_x) {
            first_weight = 1.0f - (static_cast<float>(column) * parameters.scale_x - static_cast<float>(start));
            last_weight = next_column_float * parameters.scale_x - static_cast<float>(end);
        }
    }
    return {.start = start,
            .end = end < parameters.source_width ? end : parameters.source_width - 1,
            .first_weight = first_weight,
            .last_weight = last_weight};
}

void scale_pixels(ScaleParameters const& parameters, float const* source, float* destination, std::int32_t begin, std::int32_t end) {
    auto const destination_width = static_cast<std::int32_t>(parameters.destination_width);
    auto const source_width = parameters.source_width;
    auto current_row = begin / destination_width;
    auto row = row_span(parameters, static_cast<std::uint32_t>(current_row));
    for (auto index = begin; index < end; ++index) {
        auto const pixel_row = index / destination_width;
        auto const pixel_column = static_cast<std::uint32_t>(index % destination_width);
        if (pixel_row != current_row) {
            current_row = pixel_row;
            row = row_span(parameters, static_cast<std::uint32_t>(pixel_row));
        }
        auto const column = column_span(parameters, pixel_column);
        std::array<float, CHANNELS> accumulator = {};
        auto weight_sum = 0.0f;
        if (row.start <= row.end && column.start <= column.end) {
            auto row_offset = source_width * row.start;
            for (auto source_row = row.start;; ++source_row) {
                auto row_weight = source_row == row.end ? row.last_weight : 1.0f;
                row_weight = source_row == row.start ? row.first_weight : row_weight;
                for (std::uint32_t offset = 0;; ++offset) {
                    auto column_weight = column.start + offset == column.end ? column.last_weight : 1.0f;
                    column_weight = offset == 0 ? column.first_weight : column_weight;
                    auto const* pixel = source + static_cast<std::size_t>(column.start + row_offset + offset) * CHANNELS;
                    auto const weight = row_weight * column_weight;
                    for (std::size_t channel = 0; channel < CHANNELS; ++channel) {
                        accumulator[channel] = accumulator[channel] + pixel[channel] * weight;
                    }
                    weight_sum = weight_sum + weight;
                    if (column.start + offset + 1 > column.end) {
                        break;
                    }
                }
                row_offset = row_offset + source_width;
                if (source_row + 1 > row.end) {
                    break;
                }
            }
        }
        auto const inverse = 1.0f / weight_sum;
        auto const normalization = weight_sum > 0.0001f ? inverse : 1.0f;
        auto* output = destination + static_cast<std::size_t>(index) * CHANNELS;
        for (std::size_t channel = 0; channel < CHANNELS; ++channel) {
            output[channel] = accumulator[channel] * normalization;
        }
    }
}

void interpolate_pixels(std::int32_t source_width, std::int32_t source_height, float const* source, std::int32_t destination_width,
                        std::int32_t destination_height, float* destination) {
    auto const scale_x = static_cast<float>(source_width - 1) / static_cast<float>(destination_width - 1);
    auto const scale_y = static_cast<float>(source_height - 1) / static_cast<float>(destination_height - 1);
    std::uint32_t destination_row_offset = 0;
    for (std::uint32_t row = 0; row != static_cast<std::uint32_t>(destination_height); ++row) {
        auto const row_float = static_cast<float>(row);
        auto const scaled_row = scale_y * row_float;
        auto const upper_row = saturating_unsigned_truncation(scaled_row);
        auto const next_row = upper_row + 1;
        auto const lower_row = next_row >= static_cast<std::uint32_t>(source_height) ? static_cast<std::uint32_t>(source_height - 1) : upper_row + 1;
        auto const upper_floor = static_cast<float>(saturating_unsigned_truncation(scaled_row));
        auto const row_fraction = row_float * scale_y - upper_floor;
        auto const upper_offset = upper_row * static_cast<std::uint32_t>(source_width);
        auto const lower_offset = lower_row * static_cast<std::uint32_t>(source_width);
        auto const upper_weight = 1.0f - row_fraction;
        for (std::uint32_t column = 0; column != static_cast<std::uint32_t>(destination_width); ++column) {
            auto const column_float = static_cast<float>(column);
            auto const scaled_column = scale_x * column_float;
            auto const left_column = saturating_unsigned_truncation(scaled_column);
            auto const next_column = left_column + 1;
            auto const right_column = next_column >= static_cast<std::uint32_t>(source_width) ? static_cast<std::uint32_t>(source_width - 1) : left_column + 1;
            auto const left_floor = static_cast<float>(saturating_unsigned_truncation(scaled_column));
            auto const column_fraction = column_float * scale_x - left_floor;
            auto const* upper_left = source + static_cast<std::size_t>(upper_offset + left_column) * CHANNELS;
            auto const* upper_right = source + static_cast<std::size_t>(right_column + upper_offset) * CHANNELS;
            auto const* lower_left = source + static_cast<std::size_t>(lower_offset + left_column) * CHANNELS;
            auto const* lower_right = source + static_cast<std::size_t>(right_column + lower_offset) * CHANNELS;
            auto const left_weight = 1.0f - column_fraction;
            auto* output = destination + static_cast<std::size_t>(destination_row_offset + column) * CHANNELS;
            for (std::size_t channel = 0; channel < CHANNELS; ++channel) {
                auto const upper = upper_left[channel] * left_weight + column_fraction * upper_right[channel];
                auto const lower = lower_left[channel] * left_weight + column_fraction * lower_right[channel];
                output[channel] = upper * upper_weight + row_fraction * lower;
            }
        }
        destination_row_offset = destination_row_offset + static_cast<std::uint32_t>(destination_width);
    }
}

}

void scale_float_image(std::int32_t source_width, std::int32_t source_height, float const* source, std::int32_t destination_width,
                       std::int32_t destination_height, float* destination, bool parallel) {
    if (source_width == 0 || source_height == 0 || destination_width == 0 || destination_height == 0) {
        return;
    }
    if (source_width == destination_width && source_height == destination_height) {
        std::memcpy(destination, source, static_cast<std::size_t>(static_cast<std::int64_t>(source_width) * source_height) * CHANNELS * sizeof(float));
        return;
    }
    if (destination_width > source_width && destination_height > source_height) {
        interpolate_pixels(source_width, source_height, source, destination_width, destination_height, destination);
        return;
    }
    auto scale_x = static_cast<float>(source_width - 1);
    auto const interpolated_scale_x = scale_x / static_cast<float>(destination_width - 1);
    scale_x = destination_width < 2 ? scale_x : interpolated_scale_x;
    scale_x = destination_width > source_width ? scale_x : static_cast<float>(source_width) / static_cast<float>(destination_width);
    auto scale_y = static_cast<float>(source_height - 1);
    auto const interpolated_scale_y = scale_y / static_cast<float>(destination_height - 1);
    scale_y = destination_height < 2 ? scale_y : interpolated_scale_y;
    scale_y = destination_height > source_height ? scale_y : static_cast<float>(source_height) / static_cast<float>(destination_height);
    ScaleParameters const parameters = {.scale_x = scale_x,
                                        .scale_y = scale_y,
                                        .source_height = static_cast<std::uint32_t>(source_height),
                                        .destination_height = static_cast<std::uint32_t>(destination_height),
                                        .source_width = static_cast<std::uint32_t>(source_width),
                                        .destination_width = static_cast<std::uint32_t>(destination_width),
                                        .exact_x = scale_x - std::floor(scale_x) == 0.0f,
                                        .exact_y = scale_y - std::floor(scale_y) == 0.0f};
    ParallelOptions const options = {.thread_count = parallel ? AUTOMATIC_THREAD_COUNT : SINGLE_THREAD_COUNT, .priority = parallel_priority()};
    ParallelRangeBody const body = [&](std::int32_t begin, std::int32_t end) { scale_pixels(parameters, source, destination, begin, end); };
    options.parallel_for(0, destination_height * destination_width, body);
}

}
