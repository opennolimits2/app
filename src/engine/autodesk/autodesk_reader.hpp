#pragma once

#include "engine/autodesk/autodesk_model.hpp"
#include "engine/autodesk/texture_map_3ds.hpp"
#include "engine/file.hpp"
#include "engine/file_decode_exception.hpp"
#include "engine/model_loader.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <typeinfo>
#include <vector>

namespace engine {
struct JobState;
}

namespace engine::autodesk {
using NameBuffer = std::array<char, 0x100>;

enum class NodeType {
    object,
    camera,
    light,
};

enum class ChunkId : std::uint16_t {
    m3d_version = 0x0002,
    color_float = 0x0010,
    color_24 = 0x0011,
    linear_color_24 = 0x0012,
    linear_color_float = 0x0013,
    int_percentage = 0x0030,
    master_scale = 0x0100,
    solid_background = 0x1200,
    ambient_light = 0x2100,
    mesh_data = 0x3d3d,
    named_object = 0x4000,
    triangle_object = 0x4100,
    point_array = 0x4110,
    face_array = 0x4120,
    mesh_material_group = 0x4130,
    texture_vertices = 0x4140,
    smooth_group = 0x4150,
    mesh_matrix = 0x4160,
    mesh_color = 0x4165,
    direct_light = 0x4600,
    spotlight = 0x4610,
    light_off = 0x4620,
    light_attenuate = 0x4625,
    light_inner_range = 0x4659,
    light_outer_range = 0x465a,
    light_multiplier = 0x465b,
    camera = 0x4700,
    camera_see_cone = 0x4710,
    camera_ranges = 0x4720,
    m3d_magic = 0x4d4d,
    viewport_layout = 0x7001,
    material_name = 0xa000,
    material_ambient = 0xa010,
    material_diffuse = 0xa020,
    material_specular = 0xa030,
    material_shininess = 0xa040,
    material_shininess_strength = 0xa041,
    material_transparency = 0xa050,
    material_two_sided = 0xa081,
    material_texture_map = 0xa200,
    material_reflection_map = 0xa220,
    material_bump_map = 0xa230,
    material_bump_percent = 0xa252,
    map_name = 0xa300,
    map_u_scale = 0xa354,
    map_v_scale = 0xa356,
    map_u_offset = 0xa358,
    map_v_offset = 0xa35a,
    material_entry = 0xafff,
    keyframer_data = 0xb000,
    object_node_tag = 0xb002,
    camera_node_tag = 0xb003,
    light_node_tag = 0xb005,
    node_header = 0xb010,
    instance_name = 0xb011,
    pivot = 0xb013,
    position_track_tag = 0xb020,
    rotation_track_tag = 0xb021,
    scale_track_tag = 0xb022,
    node_id = 0xb030,
};
}
