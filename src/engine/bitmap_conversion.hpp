#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::BitmapConversion {

inline constexpr std::size_t LINEAR_TO_SRGB_TABLE_SIZE = 3140;

std::array<float, 256>& srgb_to_linear_table();
std::array<std::uint8_t, LINEAR_TO_SRGB_TABLE_SIZE>& linear_to_srgb_table();

std::uint8_t linear_to_srgb_byte(float value);
std::uint8_t unit_to_byte(float value);

void convert_8888_to_float_scaled(std::uint8_t const* source, std::int32_t width, std::int32_t height, std::int32_t pitch, float* destination,
                                  std::int32_t destination_width, std::int32_t destination_height, bool srgb);
void convert_8888_to_float(std::uint8_t const* source, std::int32_t width, std::int32_t height, std::int32_t pitch, float* destination, bool srgb);
void halve_float(std::int32_t width, std::int32_t height, float const* source, std::int32_t destination_width, std::int32_t destination_height,
                 float* destination);
void convert_float_to_8888(std::int32_t width, std::int32_t height, float const* source, std::uint8_t* destination, std::int32_t pitch, bool srgb);
void convert_float_to_8888_alpha_tested(std::int32_t width, std::int32_t height, float const* source, std::uint8_t* destination, std::int32_t pitch,
                                        bool srgb, float target_coverage);
float coverage(std::uint8_t const* data, std::int32_t width, std::int32_t height, std::int32_t row_stride, std::int32_t pixel_stride,
               std::int32_t offset, std::uint8_t threshold);
void dither_alpha(std::int32_t width, std::int32_t height, float* pixels, std::int32_t level);

}
