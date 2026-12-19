#pragma once

#include "engine/flags.hpp"

#include <cstdint>

namespace engine {
enum class TextureFlag : std::uint32_t {
    mipmaps = 1u << 0,
    point_filter = 1u << 1,
    bilinear_filter = 1u << 2,
    trilinear_filter = 1u << 3,
    anisotropic_filter = 1u << 4,
    clamp_s = 1u << 5,
    clamp_t = 1u << 6,
    clamp_r = 1u << 7,
    binary_alpha = 1u << 8,
    translucent_alpha = 1u << 9,
    automatic_mipmaps = 1u << 10,
    no_compress = 1u << 11,
    no_resize = 1u << 12,
    analyze_alpha = 1u << 13,
    cube_map = 1u << 14,
    array = 1u << 15,
    depth_without_compare = 1u << 16,
    depth_compare = 1u << 17,
    render_target = 1u << 18,
    streaming = 1u << 19,
    fill_border_color = 1u << 20,
    fill_border_alpha = 1u << 21,
    blur = 1u << 22,
    srgb = 1u << 23,
    srgb_scaling = 1u << 24,
    fix_zero_alpha = 1u << 25,
    multisample = 1u << 26,
    alpha_coverage = 1u << 27,
    coordinate_bounds = 1u << 28,
    single_channel = 1u << 29,
    resize_cube_faces = 1u << 30,
    limit_cube_faces = 1u << 31,
};
}

template <>
inline constexpr bool is_flag_enum<engine::TextureFlag> = true;

namespace engine {
inline constexpr auto clamped_texture_flags = TextureFlag::clamp_s | TextureFlag::clamp_t | TextureFlag::clamp_r;
inline constexpr auto texture_filter_flags = TextureFlag::bilinear_filter | TextureFlag::trilinear_filter | TextureFlag::anisotropic_filter;
inline constexpr auto keeps_bitmap_colors_flags = TextureFlag::no_resize | TextureFlag::render_target | TextureFlag::streaming;
}
