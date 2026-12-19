#include "nolimits/sky_model.hpp"

#include "engine/bitmap_conversion.hpp"
#include "engine/inverse_square_root.hpp"
#include "nolimits/dynamic_skybox_computation.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_owned_object.hpp"

#include <cstdint>

namespace nolimits {
namespace {
engine::Vector3<float> face_direction(std::int32_t face, float horizontal, float vertical, float flipped, engine::Vector3<float> const& previous) {
    switch (face) {
    case 0:
        return {.x = flipped, .y = 1.0f, .z = -horizontal};
    case 1:
        return {.x = flipped, .y = -1.0f, .z = horizontal};
    case 2:
        return {.x = 1.0f, .y = horizontal, .z = vertical};
    case 3:
        return {.x = -1.0f, .y = horizontal, .z = flipped};
    case 4:
        return {.x = flipped, .y = horizontal, .z = 1.0f};
    case 5:
        return {.x = flipped, .y = -horizontal, .z = -1.0f};
    default:
        return {.x = previous.y, .y = previous.x, .z = previous.z};
    }
}

engine::Vector3<float> normalized_face_direction(engine::Vector3<float> const& raw) {
    auto const negated_last = -raw.z;
    auto const partial = raw.y * raw.y + raw.x * raw.x;
    auto const squared = raw.z * raw.z + partial;
    auto const refined = engine::fast_inverse_square_root(squared);
    return {.x = raw.y * refined, .y = raw.x * refined, .z = refined * negated_last};
}

}

template <bool blue_first_order>
void DynamicSkyboxComputation::compute_face(std::int32_t face, std::int32_t first_row, std::int32_t last_row) const {
    if (first_row >= last_row) {
        return;
    }
    auto const size = face_size;
    if (size < 1) {
        return;
    }
    auto const columns = static_cast<std::uint32_t>(size);
    auto const scale = static_cast<float>(size);
    auto* row_pixels = face_pixels.get() + static_cast<std::int64_t>(size * face * size) +
                       static_cast<std::int64_t>(first_row) * static_cast<std::int64_t>(columns);
    auto direction = engine::Vector3<float>{};
    auto color = engine::Vector3<float>{};
    for (auto row = first_row; row != last_row; ++row) {
        auto const row_position = (static_cast<float>(row) + 0.5f) / scale;
        auto const vertical = row_position * 2.0f + -1.0f;
        auto const flipped = -row_position * 2.0f - -1.0f;
        for (std::uint32_t column = 0; column != columns; ++column) {
            auto const column_position = (static_cast<float>(static_cast<std::int32_t>(column)) + 0.5f) / scale;
            auto const horizontal = column_position * 2.0f + -1.0f;
            direction = normalized_face_direction(face_direction(face, horizontal, vertical, flipped, direction));
            sky_color(direction, color);
            auto const red = static_cast<std::uint32_t>(engine::BitmapConversion::linear_to_srgb_byte(color.x));
            auto const green = static_cast<std::uint32_t>(engine::BitmapConversion::linear_to_srgb_byte(color.y));
            auto const blue = static_cast<std::uint32_t>(engine::BitmapConversion::linear_to_srgb_byte(color.z));
            if (blue_first_order) {
                row_pixels[column] = 0xff000000u | red << 16 | green << 8 | blue;
            } else {
                row_pixels[column] = 0xff000000u | blue << 16 | green << 8 | red;
            }
        }
        row_pixels += columns;
    }
}

void DynamicSkyboxComputation::compute_face_bgra(std::int32_t face, std::int32_t first_row, std::int32_t last_row) const {
    compute_face<true>(face, first_row, last_row);
}

void DynamicSkyboxComputation::compute_face_rgba(std::int32_t face, std::int32_t first_row, std::int32_t last_row) const {
    compute_face<false>(face, first_row, last_row);
}
}
