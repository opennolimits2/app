#include "nolimits/water.hpp"

#include "engine/allege.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/channel_byte.hpp"

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace nolimits {

namespace {

constexpr double TWO_PI = engine::radians(360.0);
constexpr auto MINIMUM_FRACTION = 0.001f;

std::int32_t reversed_bits(std::int32_t value, std::int32_t bit_count) {
    std::uint32_t reversed = 0;
    for (std::int32_t bit = 0; bit < bit_count; ++bit) {
        auto const mask = (static_cast<std::uint32_t>(value) >> bit) & 1u;
        reversed |= (0u - mask) & (1u << (bit_count - 1 - bit));
    }
    return static_cast<std::int32_t>(reversed);
}

}

ButterflyElement& ButterflyTable::element(std::int32_t stage, std::int32_t point) {
    ASSERT(stage >= 0 && stage < stage_count);
    ASSERT(point >= 0 && point < point_count);
    return elements[static_cast<std::int32_t>(static_cast<std::uint32_t>(stage_count) * static_cast<std::uint32_t>(point) + static_cast<std::uint32_t>(stage))];
}

ButterflyElement const& ButterflyTable::element(std::int32_t stage, std::int32_t point) const {
    ASSERT(stage >= 0 && stage < stage_count);
    ASSERT(point >= 0 && point < point_count);
    return elements[static_cast<std::int64_t>(point) * stage_count + stage];
}

GaussianPair next_gaussian_pair(engine::PseudoNumberGeneratorMT19937* generator) {
    auto const first = generator->next_fraction();
    auto const second = generator->next_fraction();
    auto const angle_fraction = first > MINIMUM_FRACTION ? std::fmin(first, 1.0f) : MINIMUM_FRACTION;
    auto const radius_fraction = second > MINIMUM_FRACTION ? std::fmin(second, 1.0f) : MINIMUM_FRACTION;
    auto const angle = static_cast<float>(static_cast<double>(angle_fraction) * TWO_PI);
    auto const radius = std::sqrt(std::log(radius_fraction) * -2.0f);
    auto const sine = std::sin(angle);
    auto const cosine = std::cos(angle);
    return {.first = cosine * radius, .second = sine * radius};
}

ButterflyTable create_butterfly_table(std::int32_t point_count) {
    ASSERT(point_count >= 1 && std::has_single_bit(static_cast<std::uint32_t>(point_count)));
    auto const exact_stage_count = std::log2(static_cast<double>(point_count));
    auto const stage_rounding = exact_stage_count < 0.0 ? -0x1.ffffffffffffcp-2 : 0.5;
    ButterflyTable table = {.elements = {}, .stage_count = static_cast<std::int32_t>(exact_stage_count + stage_rounding), .point_count = point_count};
    auto const cell_count = static_cast<std::int32_t>(static_cast<std::uint32_t>(point_count) * static_cast<std::uint32_t>(table.stage_count));
    if (cell_count != 0) {
        table.elements.resize(static_cast<std::size_t>(static_cast<std::int64_t>(cell_count)));
    }
    if (table.stage_count < 1) {
        return table;
    }
    auto const point_count_as_float = static_cast<double>(static_cast<float>(point_count));
    auto const point_count_as_double = static_cast<double>(point_count);
    for (std::int32_t point = 0; point < point_count; ++point) {
        auto const point_as_double = static_cast<double>(point);
        auto const point_as_float = static_cast<float>(point);
        for (std::int32_t stage = 0; stage < table.stage_count; ++stage) {
            auto const period = std::ldexp(1.0, stage + 1);
            auto turns = point_count_as_float / period * point_as_double;
            turns = std::fmod(turns, point_count_as_double);
            turns = static_cast<double>(static_cast<float>(turns));
            auto const angle = turns * TWO_PI / point_count_as_float;
            auto const sine = std::sin(angle);
            auto const cosine = std::cos(angle);
            auto const half_period = std::ldexp(1.0, stage);
            auto const phase = std::fmod(point_as_double, period);
            auto const upper_half = !(phase < half_period);
            float first_index;
            float second_index;
            if (stage == 0) {
                if (upper_half) {
                    first_index = static_cast<float>(reversed_bits(point - 1, table.stage_count));
                    second_index = static_cast<float>(reversed_bits(point, table.stage_count));
                } else {
                    first_index = static_cast<float>(reversed_bits(point, table.stage_count));
                    second_index = static_cast<float>(reversed_bits(point + 1, table.stage_count));
                }
            } else {
                auto const half = static_cast<std::int32_t>(half_period);
                if (upper_half) {
                    first_index = static_cast<float>(point - half);
                    second_index = point_as_float;
                } else {
                    first_index = point_as_float;
                    second_index = static_cast<float>(point + half);
                }
            }
            auto& cell = table.element(stage, point);
            cell.cosine = static_cast<float>(cosine);
            cell.sine = static_cast<float>(sine);
            cell.first_index = first_index;
            cell.second_index = second_index;
        }
    }
    return table;
}

engine::IntrusivePointer<engine::Bitmap> create_butterfly_bitmap(std::int32_t size) {
    auto table = create_butterfly_table(size);
    auto bitmap = engine::create_bitmap();
    engine::BitmapSize const bitmap_size = {.width = table.stage_count, .height = table.point_count};
    bitmap->set_size(bitmap_size);
    if (bitmap_size.height < 1 || bitmap_size.width < 1) {
        return bitmap;
    }
    auto const& constant_table = std::as_const(table);
    for (std::int32_t row = 0; row != bitmap_size.height; ++row) {
        for (std::int32_t column = 0; column != bitmap_size.width; ++column) {
            auto const& element = constant_table.element(column, row);
            auto const red = byte_from_fraction(element.cosine);
            auto const green = byte_from_fraction(element.sine);
            auto const blue = byte_from_fraction(element.first_index);
            auto* const target = bitmap.get();
            target->pixels[static_cast<std::int64_t>(row) * target->size.width + column] =
                0xff000000 | (static_cast<std::uint32_t>(blue) << 16) | (static_cast<std::uint32_t>(green) << 8) | red;
        }
    }
    return bitmap;
}

engine::IntrusivePointer<engine::Bitmap> create_ocean_spectrum_bitmap(std::int32_t size, engine::Vector2<float> const* wind, float patch_size, float amplitude,
                                                              float wind_scale) {
    auto bitmap = engine::create_bitmap();
    bitmap->set_size({.width = size, .height = size});
    if (size < 1) {
        return bitmap;
    }
    auto const wind_length = std::sqrt(wind->x * wind->x + wind->y * wind->y);
    auto const scaled_wind_x = wind->x / wind_length * wind_scale;
    auto const scaled_wind_y = wind->y / wind_length * wind_scale;
    auto const half_size = static_cast<double>(size) * 0.5;
    auto const patch_size_as_double = static_cast<double>(patch_size);
    auto const half_size_as_float = static_cast<float>(size) * 0.5f;
    auto const wind_speed = std::sqrt(scaled_wind_x * scaled_wind_x + scaled_wind_y * scaled_wind_y);
    auto const largest_wave = wind_speed * wind_speed / 9.81f;
    auto const damping_scale = patch_size / 2000.0f;
    auto const damping = damping_scale * damping_scale;
    auto const direction_x = scaled_wind_x / wind_speed;
    auto const direction_y = scaled_wind_y / wind_speed;
    auto* const pixels = bitmap->pixels.get();
    auto const stride = static_cast<std::int64_t>(bitmap->size.width);
    for (std::int32_t row = 0; row < size; ++row) {
        auto const row_wave_number = (static_cast<float>(row) - half_size_as_float) * engine::radians(360.0f) / patch_size;
        auto const row_squared = row_wave_number * row_wave_number;
        for (std::int32_t column = 0; column < size; ++column) {
            auto const column_wave_number = static_cast<float>((static_cast<double>(column) - half_size) * TWO_PI / patch_size_as_double);
            auto const wave_number = std::sqrt(column_wave_number * column_wave_number + row_squared);
            auto const limited_wave_number = static_cast<double>(wave_number) < 0.0001 ? 0.0001f : wave_number;
            auto const squared = limited_wave_number * limited_wave_number;
            auto const spectrum = amplitude / (squared * squared);
            auto const row_alignment = direction_y * (row_wave_number / wave_number);
            auto const alignment = (column_wave_number / wave_number) * direction_x + row_alignment;
            auto const energy = alignment * alignment * spectrum;
            auto const wave_length_term = largest_wave * (largest_wave * squared);
            auto const suppression = std::exp(-1.0 / static_cast<double>(wave_length_term));
            auto const scaled_energy = suppression * static_cast<double>(energy);
            auto const damped = std::exp(damping * -(limited_wave_number * limited_wave_number));
            auto const value = static_cast<float>(scaled_energy * static_cast<double>(damped));
            auto const gray = byte_from_fraction(value);
            pixels[static_cast<std::int64_t>(row) * stride + column] = 0xff000000 | static_cast<std::uint32_t>(gray) * 0x10101;
        }
    }
    return bitmap;
}

}
