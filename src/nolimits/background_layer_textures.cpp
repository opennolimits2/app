#include "nolimits/background_layer_texture_rows.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/color.hpp"
#include "engine/parallel.hpp"
#include "engine/parallel_options.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/background_generator.hpp"
#include "nolimits/background_models.hpp"
#include "nolimits/background_texture_layer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <math.h>
#include <vector>

namespace nolimits {
namespace {
constexpr std::size_t MAXIMUM_SAMPLED_LAYERS = 0x100;
constexpr auto NEGATIVE_ROUNDING_BIAS = -0.49999988f;
constexpr auto CHANNEL_MAXIMUM = 255.0f;

std::int32_t rounded_index(float scaled, std::int32_t extent) {
    auto const bias = scaled < 0.0f ? NEGATIVE_ROUNDING_BIAS : 0.5f;
    auto const rounded = engine::saturating_truncation(scaled + bias);
    if (extent == 0) {
        return rounded;
    }
    if (extent == -1) {
        return 0;
    }
    return rounded % extent;
}

std::uint32_t layer_texel(engine::Bitmap const& bitmap, float x, float negative_z, engine::Vector2<float> scale) {
    auto const u = engine::fractional_part(x * scale.x + 0.5f);
    auto const v = engine::fractional_part(negative_z * scale.y + 0.5f);
    auto const width = bitmap.size.width;
    auto const height = bitmap.size.height;
    auto const column = rounded_index(u * static_cast<float>(width), width);
    auto const row = rounded_index(v * static_cast<float>(height), height);
    return bitmap.pixels[static_cast<std::int64_t>(row) * static_cast<std::int64_t>(width) + static_cast<std::int64_t>(column)];
}

engine::Vector2<float> texel_red_green(std::uint32_t texel) {
    return {.x = static_cast<float>(texel & 0xffu) / CHANNEL_MAXIMUM, .y = static_cast<float>((texel >> 8) & 0xffu) / CHANNEL_MAXIMUM};
}

float texel_blue(std::uint32_t texel) {
    return static_cast<float>((texel >> 16) & 0xffu) / CHANNEL_MAXIMUM;
}

}

engine::Vector2<float> BackgroundGenerator::resize_to_resolution(float resolution_value, std::int32_t resolution, float limit, float radius,
                                                                 engine::Bitmap& bitmap, bool srgb) {
    auto const target_size = [&](std::int32_t size) {
        auto const size_value = static_cast<float>(size);
        auto const scaled = resolution_value / size_value / limit * size_value;
        auto const bias = scaled >= 0.0f ? 0.5f : NEGATIVE_ROUNDING_BIAS;
        auto const rounded = engine::saturating_truncation(scaled + bias);
        auto const upper = std::max(resolution, size);
        auto const limited = std::min(rounded, upper);
        return rounded > 1 ? limited : 1;
    };
    auto const width = target_size(bitmap.size.width);
    auto const height = target_size(bitmap.size.height);
    bitmap.resize({.width = width, .height = height}, srgb, true);
    auto const doubled_radius = radius + radius;
    return {.x = resolution_value / static_cast<float>(width) / doubled_radius, .y = resolution_value / static_cast<float>(height) / doubled_radius};
}

void sample_background_layers(float x, float height, float z, float slope, void const*, void const*, std::size_t layer_count,
                              BackgroundTextureLayer const* layers, engine::Vector3<float>* color, float* alpha) {
    auto const count = layer_count < MAXIMUM_SAMPLED_LAYERS ? layer_count : MAXIMUM_SAMPLED_LAYERS;
    std::array<float, MAXIMUM_SAMPLED_LAYERS> weights;
    auto const layer_values_at = [](void const* entries, std::size_t index) -> TerrainLayerValues const* {
        return &(static_cast<BackgroundTextureLayer const*>(entries) + index)->values;
    };
    evaluate_automatic_layer_weights(count, {.function = layer_values_at}, layers, weights.data(), x, height, z, slope);
    *color = {};
    *alpha = 0.0f;
    auto const negative_z = -z;
    for (std::size_t index = 0; index != count; ++index) {
        auto const weight = weights[index];
        if (weight == 0.0f) {
            continue;
        }
        auto const& layer = layers[index];
        auto const* const first = layer.first_bitmap.get();
        auto const* const second = layer.second_bitmap.get();
        auto const* const mask = layer.mask_bitmap.get();
        if (first != nullptr || second != nullptr) {
            engine::Vector2<float> red_green = {.x = 1.0f, .y = 1.0f};
            auto blue = 1.0f;
            if (first != nullptr) {
                auto const texel = layer_texel(*first, x, negative_z, layer.scales[0]);
                red_green = texel_red_green(texel);
                blue = texel_blue(texel);
            }
            if (second != nullptr) {
                auto const texel = layer_texel(*second, x, negative_z, layer.scales[1]);
                auto const second_red_green = texel_red_green(texel);
                red_green = {.x = second_red_green.x * red_green.x, .y = second_red_green.y * red_green.y};
                blue = texel_blue(texel) * blue;
            }
            color->x = red_green.x * weight + color->x;
            color->y = red_green.y * weight + color->y;
            color->z = weight * blue + color->z;
        }
        if (mask == nullptr) {
            *alpha = weight + *alpha;
            continue;
        }
        auto const texel = layer_texel(*mask, x, negative_z, layer.scales[2]);
        auto const total = static_cast<std::int32_t>((texel >> 8 & 0xffu) + (texel & 0xffu) + (texel >> 16 & 0xffu));
        auto const coverage = static_cast<float>(static_cast<double>(total) / 765.0);
        *alpha = weight * coverage + *alpha;
    }
}

void BackgroundLayerTextureRows::shade(std::int32_t const& first, std::int32_t const& last) const {
    std::int64_t row = first;
    auto const last_row = last;
    if (row >= last_row) {
        return;
    }
    if (size < 1) {
        return;
    }
    for (; row != last_row; ++row) {
        auto const half = size / 2;
        auto const row_offset = static_cast<double>(half - static_cast<std::int32_t>(row));
        auto const row_distance_squared = row_offset * row_offset;
        auto const terrain_count = terrain_layers->size();
        auto const environment_count = environment_layers->size();
        auto const row_value = static_cast<float>(static_cast<std::int32_t>(row));
        auto const previous_row = static_cast<std::int32_t>(row) - 1;
        auto const next_row = static_cast<std::int32_t>(row) + 1;
        for (std::int64_t column = 0; column < size; ++column) {
            auto const column_offset = static_cast<double>(half - static_cast<std::int32_t>(column));
            auto const column_distance_squared = column_offset * column_offset;
            auto const distance_squared = row_distance_squared + column_distance_squared;
            auto const pixel_index = static_cast<std::int64_t>(row) * static_cast<std::int64_t>(bitmap->size.width) + column;
            auto const buffer_index = static_cast<std::int32_t>(size * static_cast<std::int32_t>(row) + static_cast<std::int32_t>(column));
            if (distance_squared > radius_squared) {
                bitmap->pixels[pixel_index] = 0xff000000u;
                generator->ground_alpha[buffer_index] = 0;
                continue;
            }
            auto const* const heights = generator->height_samples.data();
            auto const height = heights[buffer_index];
            auto const last_index = size - 1;
            auto const column_value = static_cast<std::int32_t>(column);
            auto const left = column > 1 ? std::min(column_value - 1, last_index) : 0;
            auto const clamped_row = row > 0 ? std::min(static_cast<std::int32_t>(row), last_index) : 0;
            auto const row_base = clamped_row * size;
            auto const height_difference = [&](std::int32_t index) { return std::fabs(height - heights[index]); };
            auto steepest = height_difference(row_base + left);
            steepest = steepest > 0.0f ? steepest : 0.0f;
            auto const right = std::min(column_value + 1, last_index);
            auto candidate = height_difference(row_base + right);
            steepest = candidate > steepest ? candidate : steepest;
            auto const clamped_column = column == 0 ? 0 : std::min(column_value, last_index);
            auto const above = row > 1 ? std::min(previous_row, last_index) : 0;
            candidate = height_difference(above * size + clamped_column);
            steepest = candidate > steepest ? candidate : steepest;
            auto const below = row < 0 ? 0 : std::min(next_row, last_index);
            candidate = height_difference(below * size + clamped_column);
            steepest = candidate > steepest ? candidate : steepest;
            auto const slope_radians = atan2f(steepest, cell_size);
            auto const slope = static_cast<float>(static_cast<double>(slope_radians) * 57.29577951308232);
            auto const inverse_resolution = 1.0f / static_cast<float>(generator->texture_resolution);
            auto const column_unit = inverse_resolution * static_cast<float>(column_value) * 2.0f - 1.0f;
            auto const blend_radius = generator->blend_radius;
            auto const radius_step = blend_radius * inverse_resolution;
            auto const x = column_unit * blend_radius + radius_step;
            auto const row_unit = inverse_resolution * row_value * 2.0f - 1.0f;
            auto const z = -row_unit * blend_radius - radius_step;
            engine::Vector3<float> environment_color;
            float environment_alpha;
            sample_background_layers(x, height, z, slope, nullptr, nullptr, environment_count, environment_layers->data(), &environment_color,
                                     &environment_alpha);
            if (layer_count != 0) {
                auto const flipped_z = row_unit * blend_radius + radius_step;
                auto const half_size = generator->blend_half_size;
                auto const angle = atan2f(x, flipped_z);
                auto const angle_value = static_cast<double>(angle);
                auto theta = angle < 0.0f ? angle_value + engine::radians(360.0) : angle_value;
                double edge_x;
                double edge_z;
                if (theta > engine::radians(45.0) && theta <= engine::radians(135.0)) {
                    edge_x = static_cast<double>(half_size);
                    edge_z = std::tan(theta + engine::radians(-90.0)) * edge_x;
                } else if (theta > engine::radians(135.0) && theta <= engine::radians(225.0)) {
                    edge_z = static_cast<double>(half_size);
                    edge_x = std::tan(theta + engine::radians(-180.0)) * -edge_z;
                } else if (theta > engine::radians(225.0) && theta <= engine::radians(315.0)) {
                    edge_x = static_cast<double>(-half_size);
                    edge_z = std::tan(theta + engine::radians(-270.0)) * edge_x;
                } else {
                    theta = theta > engine::radians(180.0) ? theta + engine::radians(-360.0) : theta;
                    edge_z = static_cast<double>(-half_size);
                    edge_x = std::tan(theta) * -edge_z;
                }
                auto const sine = std::sin(theta);
                auto const cosine = std::cos(theta);
                auto const radius = static_cast<double>(blend_radius);
                auto const rim_x = sine * radius;
                auto const rim_x_offset = rim_x - edge_x;
                auto const rim_x_squared = rim_x_offset * rim_x_offset;
                auto const negative_cosine = -cosine;
                auto const rim_z = radius * negative_cosine;
                auto const rim_z_offset = rim_z - edge_z;
                auto const rim_z_squared = rim_z_offset * rim_z_offset;
                auto const rim_distance = std::sqrt(rim_x_squared + rim_z_squared);
                auto const point_x_offset = static_cast<double>(x) - edge_x;
                auto const point_x_squared = point_x_offset * point_x_offset;
                auto const point_z_offset = static_cast<double>(z) - edge_z;
                auto const point_z_squared = point_z_offset * point_z_offset;
                auto const point_distance = std::sqrt(point_z_squared + point_x_squared);
                auto const ratio = static_cast<float>(point_distance / rim_distance);
                auto const scaled_ratio = ratio * 4.0f;
                auto const limited_ratio = scaled_ratio < 1.0f ? scaled_ratio : 1.0f;
                auto const clamped_ratio = scaled_ratio > 0.0f ? limited_ratio : 0.0f;
                auto const squared_ratio = clamped_ratio * clamped_ratio;
                auto const smooth_ratio = squared_ratio * (clamped_ratio * -2.0f + 3.0f);
                if (smooth_ratio < 1.0f) {
                    engine::Vector3<float> terrain_color;
                    float terrain_alpha;
                    sample_background_layers(x, height, z, slope, nullptr, nullptr, terrain_count, terrain_layers->data(), &terrain_color,
                                             &terrain_alpha);
                    auto const inverse_ratio = 1.0f - smooth_ratio;
                    environment_color.x = terrain_color.x * inverse_ratio + environment_color.x * smooth_ratio;
                    environment_color.y = terrain_color.y * inverse_ratio + environment_color.y * smooth_ratio;
                    environment_color.z = terrain_color.z * inverse_ratio + smooth_ratio * environment_color.z;
                }
            }
            engine::PackedColor color;
            color.set_red_fraction(environment_color.x);
            color.set_green_fraction(environment_color.y);
            color.set_blue_fraction(environment_color.z);
            color.set_alpha(0xff);
            std::int32_t alpha_byte;
            if (!(environment_alpha > 0.0f)) {
                alpha_byte = 0;
            } else if (!(environment_alpha < 1.0f)) {
                alpha_byte = 0xff;
            } else {
                auto const scaled = environment_alpha * CHANNEL_MAXIMUM;
                alpha_byte = engine::saturating_truncation(scaled + (scaled < 0.0f ? NEGATIVE_ROUNDING_BIAS : 0.5f));
            }
            bitmap->pixels[pixel_index] = color.channels;
            generator->ground_alpha[buffer_index] = static_cast<std::uint8_t>(alpha_byte);
        }
    }
}

}
