#pragma once

#include "engine/bitmap_size.hpp"
#include "engine/dds_file.hpp"
#include "engine/pixel_format.hpp"
#include "engine/texture_flag.hpp"
#include "engine/texture_image.hpp"
#include "engine/texture_image_levels.hpp"

#include <cstdint>
#include <string>

namespace engine {

void select_texture_format_and_size(BitmapSize size, PixelFormat format, TextureFlag flags, PixelFormat requested_format, BitmapSize* out_size,
                                    PixelFormat* out_format, TextureFlag* out_flags);

std::string pixel_format_name(PixelFormat format);
std::int32_t compute_pitch_width_bytes_for_tc_format(PixelFormat format, std::int32_t width);
void convert_image_formats(PixelFormat source_format, std::int32_t width, std::int32_t height, PixelFormat target_format, std::uint8_t const* source,
                           std::int32_t pitch, std::uint64_t data_size, TextureImage* output, bool parallel);
void extract_channel(std::int32_t channel, std::int32_t width, std::int32_t height, std::uint8_t const* source, std::int32_t pitch,
                     PixelFormat target_format, TextureImage* output);
void extract_two_channels(std::int32_t first_channel, std::int32_t second_channel, std::int32_t width, std::int32_t height, std::uint8_t const* source,
                          std::int32_t pitch, PixelFormat target_format, TextureImage* output);
void extract_float_channel(std::int32_t channel, std::int32_t width, std::int32_t height, std::uint8_t const* source, std::int32_t pitch,
                           PixelFormat target_format, TextureImage* output);
void reduce_color_format(bool bgra, std::int32_t width, std::int32_t height, std::uint8_t const* source, std::int32_t pitch, PixelFormat target_format,
                         TextureImage* output);
void swap_red_and_blue_channels(std::int32_t width, std::int32_t height, std::uint8_t const* source, std::int32_t pitch, PixelFormat target_format,
                                TextureImage* output);
void fix_zero_alpha(bool alpha_tested, bool linear, BitmapSize const* size, std::int32_t pitch, std::uint32_t* pixels);

void create_2d_texture_image_from_bitmap(bool copy_bitmap_data, BitmapSize const* bitmap_size, PixelFormat bitmap_image_format,
                                         std::uint8_t const* bitmap_image_data, std::int32_t bitmap_pitch_width_pixels, PixelFormat texture_format,
                                         TextureFlag* flags, bool parallel, TextureImageLevels* images, TextureFlag* texture_flags);
void create_2d_texture_image_from_dds(bool copy_dds_data, DDSFile const* dds, std::int32_t image_index, PixelFormat texture_format, TextureFlag* flags,
                                      TextureImageLevels* images, TextureFlag* texture_flags);

bool core_profile_context();

inline PixelFormat luma_format() {
    return core_profile_context() ? PixelFormat::r8 : PixelFormat::luminance8;
}

}

namespace engine::GraphTools {

void scale_image(std::uint32_t source_width, std::uint32_t source_height, std::int32_t source_pitch, std::uint32_t const* source,
                 std::uint32_t destination_width, std::uint32_t destination_height, std::int32_t destination_pitch, std::uint32_t* destination, bool bgra,
                 bool srgb, bool parallel);

}
