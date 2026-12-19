#pragma once

#include "engine/flags.hpp"

#include <cstdint>

namespace engine {

enum class ShaderFlag : std::uint32_t {
    sorted = 0x1,
    blended = 0x2,
    scaled = 0x4,
    shader_vertex_buffer = 0x8,
    position_dependent = 0x10,
    autosprite = 0x20,
    no_motion_stencil = 0x40,
    static_object = 0x80,
    instanced = 0x100,
    no_motion_vectors = 0x200,
    unlit = 0x400,
    depth_pass = 0x800,
    deformed = 0x1000,
    skinned = 0x2000,
    float_color = 0x4000,
    diffuse_decal = 0x8000,
    direct3d_11_program = 0x30000,
    direct3d_9_program = 0x80000,
    merge_vertices = 0x100000,
    compact_vertices = 0x200000,
    screen_space = 0x400000,
    cutout = 0x800000,
    unculled = 0x2000000,
    screen_space_sorting = 0x4000000,
    camera_relative_instances = 0x8000000,
    no_inverse_matrix = 0x10000000,
    faded_instances = 0x20000000,
    report_warnings = 0x40000000,
    debug = 0x80000000,
};

}

template <>
inline constexpr bool is_flag_enum<engine::ShaderFlag> = true;
