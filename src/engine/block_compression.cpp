#include "engine/block_compression.hpp"

#include "engine/bc1_block.hpp"
#include "engine/bc2_block.hpp"
#include "engine/bc3_block.hpp"
#include "engine/bc4_block.hpp"

#include <array>
#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace engine {
namespace {
constexpr std::array SIX_STEP_LOW_WEIGHTS = {5.0f / 5.0f, 4.0f / 5.0f, 3.0f / 5.0f, 2.0f / 5.0f, 1.0f / 5.0f, 0.0f / 5.0f};
constexpr std::array SIX_STEP_HIGH_WEIGHTS = {0.0f / 5.0f, 1.0f / 5.0f, 2.0f / 5.0f, 3.0f / 5.0f, 4.0f / 5.0f, 5.0f / 5.0f};
constexpr std::array EIGHT_STEP_LOW_WEIGHTS = {7.0f / 7.0f, 6.0f / 7.0f, 5.0f / 7.0f, 4.0f / 7.0f, 3.0f / 7.0f, 2.0f / 7.0f, 1.0f / 7.0f, 0.0f / 7.0f};
constexpr std::array EIGHT_STEP_HIGH_WEIGHTS = {0.0f / 7.0f, 1.0f / 7.0f, 2.0f / 7.0f, 3.0f / 7.0f, 4.0f / 7.0f, 5.0f / 7.0f, 6.0f / 7.0f, 7.0f / 7.0f};
constexpr std::array THREE_STEP_LOW_WEIGHTS = {2.0f / 2.0f, 1.0f / 2.0f, 0.0f / 2.0f};
constexpr std::array THREE_STEP_HIGH_WEIGHTS = {0.0f / 2.0f, 1.0f / 2.0f, 2.0f / 2.0f};
constexpr std::array FOUR_STEP_LOW_WEIGHTS = {3.0f / 3.0f, 2.0f / 3.0f, 1.0f / 3.0f, 0.0f / 3.0f};
constexpr std::array FOUR_STEP_HIGH_WEIGHTS = {0.0f / 3.0f, 1.0f / 3.0f, 2.0f / 3.0f, 3.0f / 3.0f};
constexpr std::array<std::size_t, 3> THREE_COLOR_ORDER = {0, 2, 1};
constexpr std::array<std::size_t, 4> FOUR_COLOR_ORDER = {0, 2, 3, 1};
constexpr std::array<std::size_t, 6> SIX_ALPHA_ORDER = {0, 2, 3, 4, 5, 1};
constexpr std::array<std::size_t, 8> EIGHT_ALPHA_ORDER = {0, 2, 3, 4, 5, 6, 7, 1};
constexpr Vector3<float> LUMINANCE = {.x = 0.2125f / 0.7154f, .y = 1.0f, .z = 0.0721f / 0.7154f};
constexpr Vector3<float> INVERSE_LUMINANCE = {.x = 0.7154f / 0.2125f, .y = 1.0f, .z = 0.7154f / 0.0721f};
constexpr float COLOR_CONVERGENCE = (0.25f / 64.0f) * (0.25f / 64.0f);
constexpr std::size_t MAXIMUM_ITERATIONS = 8;

using AlphaErrors = std::array<float, BLOCK_PIXEL_COUNT>;
using ColorErrors = std::array<Vector3<float>, BLOCK_PIXEL_COUNT>;
using BlockColors = std::array<Vector4<float>, BLOCK_PIXEL_COUNT>;

float clamp_unit(float value) {
    if (value < 0.0f) {
        return 0.0f;
    }
    if (value > 1.0f) {
        return 1.0f;
    }
    return value;
}

void diffuse_alpha_error(AlphaErrors& errors, std::size_t index, float difference) {
    auto const not_last_column = (index & 3) != 3;
    if (not_last_column) {
        errors[index + 1] += difference * (7.0f / 16.0f);
    }
    if (index >= 12) {
        return;
    }
    if ((index & 3) != 0) {
        errors[index + 3] += difference * (3.0f / 16.0f);
    }
    errors[index + 4] += difference * (5.0f / 16.0f);
    if (not_last_column) {
        errors[index + 5] += difference * (1.0f / 16.0f);
    }
}

std::uint8_t alpha_byte(float value) {
    return static_cast<std::uint8_t>(static_cast<std::int32_t>(value * 255.0f + 0.5f));
}
}

void optimize_alpha(float* low_result, float* high_result, float const* points, std::size_t steps) {
    auto const* low_weights = steps == 6 ? SIX_STEP_LOW_WEIGHTS.data() : EIGHT_STEP_LOW_WEIGHTS.data();
    auto const* high_weights = steps == 6 ? SIX_STEP_HIGH_WEIGHTS.data() : EIGHT_STEP_HIGH_WEIGHTS.data();
    auto low = 1.0f;
    auto high = 0.0f;
    if (steps == 8) {
        for (std::size_t point = 0; point < BLOCK_PIXEL_COUNT; ++point) {
            if (points[point] < low) {
                low = points[point];
            }
            if (points[point] > high) {
                high = points[point];
            }
        }
    } else {
        for (std::size_t point = 0; point < BLOCK_PIXEL_COUNT; ++point) {
            if (points[point] < low && points[point] > 0.0f) {
                low = points[point];
            }
            if (points[point] > high && points[point] < 1.0f) {
                high = points[point];
            }
        }
        if (low == high) {
            high = 1.0f;
        }
    }
    auto const step_span = static_cast<float>(steps - 1);
    for (std::size_t iteration = 0; iteration < MAXIMUM_ITERATIONS; ++iteration) {
        if (high - low < 1.0f / 256.0f) {
            break;
        }
        auto const scale = step_span / (high - low);
        std::array<float, 8> step_values = {};
        for (std::size_t step = 0; step < steps; ++step) {
            step_values[step] = low_weights[step] * low + high_weights[step] * high;
        }
        if (steps == 6) {
            step_values[6] = 0.0f;
            step_values[7] = 1.0f;
        }
        auto low_slope = 0.0f;
        auto high_slope = 0.0f;
        auto low_curvature = 0.0f;
        auto high_curvature = 0.0f;
        for (std::size_t point = 0; point < BLOCK_PIXEL_COUNT; ++point) {
            auto const dot = (points[point] - low) * scale;
            std::size_t step = 0;
            if (dot <= 0.0f) {
                step = steps == 6 && points[point] <= low * 0.5f ? 6 : 0;
            } else if (dot >= step_span) {
                step = steps == 6 && points[point] >= (high + 1.0f) * 0.5f ? 7 : steps - 1;
            } else {
                step = static_cast<std::size_t>(static_cast<std::int32_t>(dot + 0.5f));
            }
            if (step >= steps) {
                continue;
            }
            auto const difference = step_values[step] - points[point];
            low_slope += low_weights[step] * difference;
            low_curvature += low_weights[step] * low_weights[step];
            high_slope += high_weights[step] * difference;
            high_curvature += high_weights[step] * high_weights[step];
        }
        if (low_curvature > 0.0f) {
            low -= low_slope / low_curvature;
        }
        if (high_curvature > 0.0f) {
            high -= high_slope / high_curvature;
        }
        if (low > high) {
            std::swap(low, high);
        }
        if (low_slope * low_slope < 1.0f / 64.0f && high_slope * high_slope < 1.0f / 64.0f) {
            break;
        }
    }
    *low_result = clamp_unit(low);
    *high_result = clamp_unit(high);
}

std::uint16_t Bc1Block::encode_565(Vector3<float> const& color) {
    auto const red = clamp_unit(color.x);
    auto const green = clamp_unit(color.y);
    auto const blue = clamp_unit(color.z);
    return static_cast<std::uint16_t>((static_cast<std::int32_t>(red * 31.0f + 0.5f) << 11) | (static_cast<std::int32_t>(green * 63.0f + 0.5f) << 5) |
                                      static_cast<std::int32_t>(blue * 31.0f + 0.5f));
}

void Bc1Block::optimize_rgb(Vector3<float>* low_result, Vector3<float>* high_result, BlockColors const& points, std::size_t steps, BlockCompressionFlag flags) {
    auto const* low_weights = steps == 3 ? THREE_STEP_LOW_WEIGHTS.data() : FOUR_STEP_LOW_WEIGHTS.data();
    auto const* high_weights = steps == 3 ? THREE_STEP_HIGH_WEIGHTS.data() : FOUR_STEP_HIGH_WEIGHTS.data();
    auto low = has_flag(flags, BlockCompressionFlag::uniform) ? Vector3<float>{.x = 1.0f, .y = 1.0f, .z = 1.0f} : LUMINANCE;
    Vector3<float> high = {};
    for (auto const& point : points) {
        if (point.x < low.x) {
            low.x = point.x;
        }
        if (point.y < low.y) {
            low.y = point.y;
        }
        if (point.z < low.z) {
            low.z = point.z;
        }
        if (point.x > high.x) {
            high.x = point.x;
        }
        if (point.y > high.y) {
            high.y = point.y;
        }
        if (point.z > high.z) {
            high.z = point.z;
        }
    }
    Vector3<float> const axis = {.x = high.x - low.x, .y = high.y - low.y, .z = high.z - low.z};
    auto const axis_length = axis.x * axis.x + axis.y * axis.y + axis.z * axis.z;
    if (axis_length < FLT_MIN) {
        *low_result = low;
        *high_result = high;
        return;
    }
    auto const inverse_length = 1.0f / axis_length;
    Vector3<float> direction = {.x = axis.x * inverse_length, .y = axis.y * inverse_length, .z = axis.z * inverse_length};
    Vector3<float> const middle = {.x = (low.x + high.x) * 0.5f, .y = (low.y + high.y) * 0.5f, .z = (low.z + high.z) * 0.5f};
    std::array<float, 4> direction_errors = {};
    for (std::size_t point = 0; point < BLOCK_PIXEL_COUNT; ++point) {
        Vector3<float> const offset = {
            .x = (points[point].x - middle.x) * direction.x,
            .y = (points[point].y - middle.y) * direction.y,
            .z = (points[point].z - middle.z) * direction.z,
        };
        auto const red_plus_green = offset.x + offset.y;
        auto const red_minus_green = offset.x - offset.y;
        direction_errors[0] = add_square(direction_errors[0], red_plus_green + offset.z, point);
        direction_errors[1] = add_square(direction_errors[1], red_plus_green - offset.z, point);
        direction_errors[2] = add_square(direction_errors[2], red_minus_green + offset.z, point);
        direction_errors[3] = add_square(direction_errors[3], red_minus_green - offset.z, point);
    }
    auto largest_error = direction_errors[0];
    std::size_t largest_direction = 0;
    for (std::size_t candidate = 1; candidate < direction_errors.size(); ++candidate) {
        if (direction_errors[candidate] > largest_error) {
            largest_error = direction_errors[candidate];
            largest_direction = candidate;
        }
    }
    if ((largest_direction & 2) != 0) {
        std::swap(low.y, high.y);
    }
    if ((largest_direction & 1) != 0) {
        std::swap(low.z, high.z);
    }
    if (axis_length < 1.0f / 4096.0f) {
        *low_result = low;
        *high_result = high;
        return;
    }
    auto const step_span = static_cast<float>(steps - 1);
    for (std::size_t iteration = 0; iteration < MAXIMUM_ITERATIONS; ++iteration) {
        std::array<Vector3<float>, 4> step_colors = {};
        for (std::size_t step = 0; step < steps; ++step) {
            step_colors[step] = {
                .x = low.x * low_weights[step] + high.x * high_weights[step],
                .y = low.y * low_weights[step] + high.y * high_weights[step],
                .z = low.z * low_weights[step] + high.z * high_weights[step],
            };
        }
        direction = {.x = high.x - low.x, .y = high.y - low.y, .z = high.z - low.z};
        auto const length = direction.x * direction.x + direction.y * direction.y + direction.z * direction.z;
        if (length < 1.0f / 4096.0f) {
            break;
        }
        auto const scale = step_span / length;
        direction.x *= scale;
        direction.y *= scale;
        direction.z *= scale;
        auto low_curvature = 0.0f;
        auto high_curvature = 0.0f;
        Vector3<float> low_slope = {};
        Vector3<float> high_slope = {};
        for (auto const& point : points) {
            auto const dot = (point.x - low.x) * direction.x + (point.y - low.y) * direction.y + (point.z - low.z) * direction.z;
            std::size_t step = 0;
            if (dot <= 0.0f) {
                step = 0;
            } else if (dot >= step_span) {
                step = steps - 1;
            } else {
                step = static_cast<std::size_t>(dot + 0.5f);
            }
            Vector3<float> const difference = {
                .x = step_colors[step].x - point.x,
                .y = step_colors[step].y - point.y,
                .z = step_colors[step].z - point.z,
            };
            auto const low_weight = low_weights[step] * (1.0f / 8.0f);
            auto const high_weight = high_weights[step] * (1.0f / 8.0f);
            low_curvature += low_weight * low_weights[step];
            low_slope.x += low_weight * difference.x;
            low_slope.y += low_weight * difference.y;
            low_slope.z += low_weight * difference.z;
            high_curvature += high_weight * high_weights[step];
            high_slope.x += high_weight * difference.x;
            high_slope.y += high_weight * difference.y;
            high_slope.z += high_weight * difference.z;
        }
        if (low_curvature > 0.0f) {
            auto const factor = -1.0f / low_curvature;
            low.x += low_slope.x * factor;
            low.y += low_slope.y * factor;
            low.z += low_slope.z * factor;
        }
        if (high_curvature > 0.0f) {
            auto const factor = -1.0f / high_curvature;
            high.x += high_slope.x * factor;
            high.y += high_slope.y * factor;
            high.z += high_slope.z * factor;
        }
        if (low_slope.x * low_slope.x < COLOR_CONVERGENCE && low_slope.y * low_slope.y < COLOR_CONVERGENCE &&
            low_slope.z * low_slope.z < COLOR_CONVERGENCE && high_slope.x * high_slope.x < COLOR_CONVERGENCE &&
            high_slope.y * high_slope.y < COLOR_CONVERGENCE && high_slope.z * high_slope.z < COLOR_CONVERGENCE) {
            break;
        }
    }
    *low_result = low;
    *high_result = high;
}

void Bc1Block::encode_block(Vector4<float> const* pixels, bool color_key, float alpha_reference, BlockCompressionFlag flags) {
    std::size_t steps = 4;
    if (color_key) {
        std::size_t keyed = 0;
        for (std::size_t index = 0; index < BLOCK_PIXEL_COUNT; ++index) {
            if (pixels[index].w < alpha_reference) {
                ++keyed;
            }
        }
        if (keyed == BLOCK_PIXEL_COUNT) {
            colors = {0x0000, 0xffff};
            indices = 0xffffffff;
            return;
        }
        steps = keyed > 0 ? 3 : 4;
    }
    auto const dither = has_flag(flags, BlockCompressionFlag::dither_color);
    auto const uniform = has_flag(flags, BlockCompressionFlag::uniform);
    BlockColors quantized = {};
    ColorErrors errors = {};
    for (std::size_t index = 0; index < BLOCK_PIXEL_COUNT; ++index) {
        Vector3<float> color = {.x = pixels[index].x, .y = pixels[index].y, .z = pixels[index].z};
        if (dither) {
            color.x += errors[index].x;
            color.y += errors[index].y;
            color.z += errors[index].z;
        }
        auto& target = quantized[index];
        target.x = static_cast<float>(static_cast<std::int32_t>(color.x * 31.0f + 0.5f)) * (1.0f / 31.0f);
        target.y = static_cast<float>(static_cast<std::int32_t>(color.y * 63.0f + 0.5f)) * (1.0f / 63.0f);
        target.z = static_cast<float>(static_cast<std::int32_t>(color.z * 31.0f + 0.5f)) * (1.0f / 31.0f);
        target.w = 1.0f;
        if (dither) {
            Vector3<float> const difference = {
                .x = target.w * (color.x - target.x),
                .y = target.w * (color.y - target.y),
                .z = target.w * (color.z - target.z),
            };
            diffuse_color_error(errors, index, difference);
        }
        if (!uniform) {
            target.x *= LUMINANCE.x;
            target.y *= LUMINANCE.y;
            target.z *= LUMINANCE.z;
        }
    }
    Vector3<float> low = {};
    Vector3<float> high = {};
    optimize_rgb(&low, &high, quantized, steps, flags);
    auto const first_color = encode_565(uniform ? low : componentwise_product(low, INVERSE_LUMINANCE));
    auto const second_color = encode_565(uniform ? high : componentwise_product(high, INVERSE_LUMINANCE));
    if (steps == 4 && first_color == second_color) {
        colors = {first_color, second_color};
        indices = 0;
        return;
    }
    auto const first_decoded = uniform ? decode_565(first_color) : componentwise_product(decode_565(first_color), LUMINANCE);
    auto const second_decoded = uniform ? decode_565(second_color) : componentwise_product(decode_565(second_color), LUMINANCE);
    std::array<Vector3<float>, 4> step_colors = {};
    if ((steps == 3) == (first_color <= second_color)) {
        colors = {first_color, second_color};
        step_colors[0] = first_decoded;
        step_colors[1] = second_decoded;
    } else {
        colors = {second_color, first_color};
        step_colors[0] = second_decoded;
        step_colors[1] = first_decoded;
    }
    auto const* step_order = FOUR_COLOR_ORDER.data();
    if (steps == 3) {
        step_order = THREE_COLOR_ORDER.data();
        step_colors[2] = interpolated(step_colors[0], step_colors[1], 0.5f);
    } else {
        step_colors[2] = interpolated(step_colors[0], step_colors[1], 1.0f / 3.0f);
        step_colors[3] = interpolated(step_colors[0], step_colors[1], 2.0f / 3.0f);
    }
    Vector3<float> direction = {
        .x = step_colors[1].x - step_colors[0].x,
        .y = step_colors[1].y - step_colors[0].y,
        .z = step_colors[1].z - step_colors[0].z,
    };
    auto const step_span = static_cast<float>(steps - 1);
    auto const scale = first_color != second_color ? step_span / (direction.x * direction.x + direction.y * direction.y + direction.z * direction.z) : 0.0f;
    direction.x *= scale;
    direction.y *= scale;
    direction.z *= scale;
    std::uint32_t packed_indices = 0;
    errors = {};
    for (std::size_t index = 0; index < BLOCK_PIXEL_COUNT; ++index) {
        if (steps == 3 && pixels[index].w < alpha_reference) {
            packed_indices = (3u << 30) | (packed_indices >> 2);
            continue;
        }
        Vector3<float> color = {.x = pixels[index].x, .y = pixels[index].y, .z = pixels[index].z};
        if (!uniform) {
            color = componentwise_product(color, LUMINANCE);
        }
        if (dither) {
            color.x += errors[index].x;
            color.y += errors[index].y;
            color.z += errors[index].z;
        }
        auto const dot = (color.x - step_colors[0].x) * direction.x + (color.y - step_colors[0].y) * direction.y + (color.z - step_colors[0].z) * direction.z;
        std::uint32_t step = 0;
        if (dot <= 0.0f) {
            step = 0;
        } else if (dot >= step_span) {
            step = 1;
        } else {
            step = static_cast<std::uint32_t>(step_order[static_cast<std::size_t>(dot + 0.5f)]);
        }
        packed_indices = (step << 30) | (packed_indices >> 2);
        if (dither) {
            auto const weight = quantized[index].w;
            Vector3<float> const difference = {
                .x = weight * (color.x - step_colors[step].x),
                .y = weight * (color.y - step_colors[step].y),
                .z = weight * (color.z - step_colors[step].z),
            };
            diffuse_color_error(errors, index, difference);
        }
    }
    indices = packed_indices;
}

void Bc1Block::encode(Vector4<float> const* pixels, float alpha_reference, BlockCompressionFlag flags) {
    if (!has_flag(flags, BlockCompressionFlag::dither_alpha)) {
        encode_block(pixels, true, alpha_reference, flags);
        return;
    }
    AlphaErrors errors = {};
    BlockColors dithered = {};
    for (std::size_t index = 0; index < BLOCK_PIXEL_COUNT; ++index) {
        auto const alpha = pixels[index].w + errors[index];
        dithered[index] = {
            .x = pixels[index].x,
            .y = pixels[index].y,
            .z = pixels[index].z,
            .w = static_cast<float>(static_cast<std::int32_t>(alpha + 0.5f)),
        };
        diffuse_alpha_error(errors, index, alpha - dithered[index].w);
    }
    encode_block(dithered.data(), true, alpha_reference, flags);
}

void Bc2Block::encode(Vector4<float> const* colors, BlockCompressionFlag flags) {
    alpha = {0, 0};
    auto const dither = has_flag(flags, BlockCompressionFlag::dither_alpha);
    AlphaErrors errors = {};
    for (std::size_t index = 0; index < BLOCK_PIXEL_COUNT; ++index) {
        auto pixel_alpha = colors[index].w;
        if (dither) {
            pixel_alpha += errors[index];
        }
        auto const quantized = static_cast<std::uint32_t>(static_cast<std::int32_t>(pixel_alpha * 15.0f + 0.5f));
        auto& word = alpha[index >> 3];
        word >>= 4;
        word |= quantized << 28;
        if (dither) {
            diffuse_alpha_error(errors, index, pixel_alpha - static_cast<float>(quantized) * (1.0f / 15.0f));
        }
    }
    color.encode_block(colors, false, 0.0f, flags);
}

void Bc3Block::encode(Vector4<float> const* colors, BlockCompressionFlag flags) {
    auto const dither = has_flag(flags, BlockCompressionFlag::dither_alpha);
    AlphaErrors alphas = {};
    AlphaErrors errors = {};
    auto minimum = colors[0].w;
    auto maximum = colors[0].w;
    for (std::size_t index = 0; index < BLOCK_PIXEL_COUNT; ++index) {
        auto pixel_alpha = colors[index].w;
        if (dither) {
            pixel_alpha += errors[index];
        }
        alphas[index] = static_cast<float>(static_cast<std::int32_t>(pixel_alpha * 255.0f + 0.5f)) * (1.0f / 255.0f);
        if (alphas[index] < minimum) {
            minimum = alphas[index];
        } else if (alphas[index] > maximum) {
            maximum = alphas[index];
        }
        if (dither) {
            diffuse_alpha_error(errors, index, pixel_alpha - alphas[index]);
        }
    }
    color.encode_block(colors, false, 0.0f, flags);
    if (minimum == 1.0f) {
        alpha = {0xff, 0xff};
        alpha_indices = {};
        return;
    }
    std::size_t const steps = minimum == 0.0f || maximum == 1.0f ? 6 : 8;
    auto low = 0.0f;
    auto high = 0.0f;
    optimize_alpha(&low, &high, alphas.data(), steps);
    auto const low_byte = alpha_byte(low);
    auto const high_byte = alpha_byte(high);
    auto const low_value = static_cast<float>(low_byte) * (1.0f / 255.0f);
    auto const high_value = static_cast<float>(high_byte) * (1.0f / 255.0f);
    if (steps == 8 && low_byte == high_byte) {
        alpha = {low_byte, high_byte};
        alpha_indices = {};
        return;
    }
    std::array<float, 8> step_values = {};
    auto const* step_order = EIGHT_ALPHA_ORDER.data();
    if (steps == 6) {
        alpha = {low_byte, high_byte};
        step_values[0] = low_value;
        step_values[1] = high_value;
        for (std::size_t step = 1; step < 5; ++step) {
            step_values[step + 1] = (step_values[0] * static_cast<float>(5 - step) + step_values[1] * static_cast<float>(step)) * (1.0f / 5.0f);
        }
        step_values[6] = 0.0f;
        step_values[7] = 1.0f;
        step_order = SIX_ALPHA_ORDER.data();
    } else {
        alpha = {high_byte, low_byte};
        step_values[0] = high_value;
        step_values[1] = low_value;
        for (std::size_t step = 1; step < 7; ++step) {
            step_values[step + 1] = (step_values[0] * static_cast<float>(7 - step) + step_values[1] * static_cast<float>(step)) * (1.0f / 7.0f);
        }
    }
    auto const step_span = static_cast<float>(steps - 1);
    auto const scale = step_values[0] != step_values[1] ? step_span / (step_values[1] - step_values[0]) : 0.0f;
    errors = {};
    for (std::size_t set = 0; set < 2; ++set) {
        std::uint32_t indices = 0;
        for (auto index = set * 8; index < set * 8 + 8; ++index) {
            auto pixel_alpha = colors[index].w;
            if (dither) {
                pixel_alpha += errors[index];
            }
            auto const dot = (pixel_alpha - step_values[0]) * scale;
            std::uint32_t step;
            if (dot <= 0.0f) {
                step = steps == 6 && pixel_alpha <= step_values[0] * 0.5f ? 6 : 0;
            } else if (dot >= step_span) {
                step = steps == 6 && pixel_alpha >= (step_values[1] + 1.0f) * 0.5f ? 7 : 1;
            } else {
                step = static_cast<std::uint32_t>(step_order[static_cast<std::size_t>(dot + 0.5f)]);
            }
            indices = (step << 21) | (indices >> 3);
            if (dither) {
                diffuse_alpha_error(errors, index, pixel_alpha - step_values[step]);
            }
        }
        alpha_indices[set * 3] = static_cast<std::uint8_t>(indices);
        alpha_indices[set * 3 + 1] = static_cast<std::uint8_t>(indices >> 8);
        alpha_indices[set * 3 + 2] = static_cast<std::uint8_t>(indices >> 16);
    }
}

void find_bc4_end_points(float const* texels, std::uint8_t& first_red, std::uint8_t& second_red) {
    auto maximum = texels[0];
    auto minimum = texels[0];
    for (std::size_t index = 0; index < BLOCK_PIXEL_COUNT; ++index) {
        if (texels[index] < minimum) {
            minimum = texels[index];
        } else if (texels[index] > maximum) {
            maximum = texels[index];
        }
    }
    auto start = 0.0f;
    auto end = 0.0f;
    if (minimum != 0.0f && maximum != 1.0f) {
        optimize_alpha(&start, &end, texels, 8);
        auto const start_byte = static_cast<std::uint8_t>(start * 255.0f);
        auto const end_byte = static_cast<std::uint8_t>(end * 255.0f);
        first_red = end_byte;
        second_red = start_byte;
        return;
    }
    optimize_alpha(&start, &end, texels, 6);
    auto const start_byte = static_cast<std::uint8_t>(start * 255.0f);
    auto const end_byte = static_cast<std::uint8_t>(end * 255.0f);
    second_red = end_byte;
    first_red = start_byte;
}

void encode_bc4(Bc4Block* block, Vector4<float> const* colors, BlockCompressionFlag) {
    *block = {};
    std::array<float, BLOCK_PIXEL_COUNT> texels = {};
    for (std::size_t index = 0; index < BLOCK_PIXEL_COUNT; ++index) {
        texels[index] = colors[index].x;
    }
    find_bc4_end_points(texels.data(), block->first_red, block->second_red);
    block->find_closest_indices(texels.data());
}

void encode_bc5(Bc5Block* block, Vector4<float> const* colors, BlockCompressionFlag) {
    *block = {};
    std::array<float, BLOCK_PIXEL_COUNT> red_texels = {};
    std::array<float, BLOCK_PIXEL_COUNT> green_texels = {};
    for (std::size_t index = 0; index < BLOCK_PIXEL_COUNT; ++index) {
        red_texels[index] = colors[index].x;
        green_texels[index] = colors[index].y;
    }
    find_bc4_end_points(red_texels.data(), block->red.first_red, block->red.second_red);
    find_bc4_end_points(green_texels.data(), block->green.first_red, block->green.second_red);
    block->red.find_closest_indices(red_texels.data());
    block->green.find_closest_indices(green_texels.data());
}
}
