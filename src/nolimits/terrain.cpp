#include "nolimits/terrain.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/background_job.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/collision_ray.hpp"
#include "engine/color.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/engine_option.hpp"
#include "engine/entity_parameters.hpp"
#include "engine/face_list.hpp"
#include "engine/file_path.hpp"
#include "engine/foot_step_sound_setup.hpp"
#include "engine/game_object.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/index_buffer.hpp"
#include "engine/inverse_square_root.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/light.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/locale_scope.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/material_shader.hpp"
#include "engine/moving_mesh_object.hpp"
#include "engine/noise.hpp"
#include "engine/parallel.hpp"
#include "engine/parallel_options.hpp"
#include "engine/partial_texture.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_submission.hpp"
#include "engine/render_targets.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_context_acquisition.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shader.hpp"
#include "engine/shader_program.hpp"
#include "engine/shader_source.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/standard_face_list.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/system.hpp"
#include "engine/terminate_program_exception.hpp"
#include "engine/text_format.hpp"
#include "engine/texture.hpp"
#include "engine/texture_creation.hpp"
#include "engine/texture_load_options.hpp"
#include "engine/tri_list_opt/terrain_triangle_order.hpp"
#include "engine/unit_interval.hpp"
#include "engine/value_noise.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/vertex_buffer_writer.hpp"
#include "engine/vertex_conversion_scratch.hpp"
#include "engine/vertex_input_layout.hpp"
#include "engine/visible_object.hpp"
#include "engine/xml.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/compute_detail_levels_task.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_command_actions.hpp"
#include "nolimits/editor_import_export_commands.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/get_terrain_tile_entity_message.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_render_view.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_destruction.hpp"
#include "nolimits/park_environment.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_arguments.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/terrain_edit_record.hpp"
#include "nolimits/terrain_layer_values.hpp"
#include "nolimits/terrain_layers_setup.hpp"
#include "nolimits/terrain_mesh_indices.hpp"
#include "nolimits/terrain_value_clusters.hpp"
#include "nolimits/terrain_vertex.hpp"
#include "nolimits/terrain_view_job.hpp"
#include "nolimits/terrain_water_setup.hpp"
#include "nolimits/unit_system_calls.hpp"
#include "nolimits/wait_cursor_scope.hpp"
#include "nolimits/water_texture_settings.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <random>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {

namespace {
constexpr std::uint8_t HALF_RESOLUTION_TILE = 0x8;
constexpr std::uint8_t DIRTY_TILE = 0x10;
constexpr std::uint8_t HEIGHT_CHANGED = 0x2;
constexpr std::int32_t HEIGHT_BIAS = 8191;
constexpr auto HEIGHT_STEP = 0.03125;
constexpr auto LAYER_WEIGHT_SCALE = 17.0f;

}

float TerrainVertex::decoded_height() const {
    return static_cast<float>(static_cast<double>(height - HEIGHT_BIAS) * HEIGHT_STEP);
}

namespace {

std::uint16_t encoded_height(float height) {
    if (height >= 1792.0f) {
        return 0xffff;
    }
    if (height <= -255.96875f) {
        return 0;
    }
    auto const scaled = static_cast<double>(height) * 32.0;
    auto const steps = static_cast<std::int32_t>(scaled + (!(scaled >= 0) ? -0x1.ffffffffffffcp-2 : 0.5));
    if (steps > 0xe000) {
        return 0xffff;
    }
    return static_cast<std::uint16_t>(steps < -HEIGHT_BIAS ? 0 : steps + HEIGHT_BIAS);
}

std::int32_t rounded_to_integer(float value) {
    return static_cast<std::int32_t>(value + (!(value >= 0) ? -0.49999988f : 0.5f));
}

std::uint8_t layer_level(std::uint32_t weights, std::uint32_t shift) {
    auto const nibble = static_cast<std::int32_t>((weights >> shift) & 0xf);
    return static_cast<std::uint8_t>(rounded_to_integer(static_cast<float>(nibble) * LAYER_WEIGHT_SCALE));
}

std::uint32_t layer_nibble(std::uint32_t average) {
    auto const level = rounded_to_integer(static_cast<float>(average) / LAYER_WEIGHT_SCALE);
    auto const upper = level < 15 ? level : 15;
    return static_cast<std::uint32_t>(upper > 0 ? upper : 0);
}

}

bool TerrainVertex::store_height(std::uint16_t new_height) {
    if (height == new_height) {
        return false;
    }
    height = new_height;
    flags |= HEIGHT_CHANGED;
    return true;
}

void TerrainVertex::interpolate_from_corners(TerrainVertex const& first, TerrainVertex const& second, TerrainVertex const& third,
                                             TerrainVertex const& fourth) {
    auto const average_height = (first.decoded_height() + second.decoded_height() + third.decoded_height() + fourth.decoded_height()) * 0.25f;
    store_height(encoded_height(average_height));
    auto current = layer_weights;
    for (std::uint32_t shift = 0; shift != 32; shift += 4) {
        auto const sum = static_cast<std::uint32_t>(layer_level(first.layer_weights, shift)) + layer_level(second.layer_weights, shift) +
                         layer_level(third.layer_weights, shift) + layer_level(fourth.layer_weights, shift);
        store_layer_weight(current, layer_nibble((sum >> 2) & 0xff), shift);
    }
}

void TerrainVertex::interpolate_from_pair(TerrainVertex const& first, TerrainVertex const& second) {
    auto const average_height = (first.decoded_height() + second.decoded_height()) * 0.5f;
    store_height(encoded_height(average_height));
    auto current = layer_weights;
    for (std::uint32_t shift = 0; shift != 32; shift += 4) {
        auto const sum = static_cast<std::uint32_t>(layer_level(first.layer_weights, shift)) + layer_level(second.layer_weights, shift);
        store_layer_weight(current, layer_nibble(sum >> 1), shift);
    }
}

std::int32_t Terrain::clamped_index(std::int32_t index, std::int32_t last) {
    auto const lower = index < last ? index : last;
    return index > 0 ? lower : 0;
}

std::int32_t Terrain::tile_coordinate(std::int32_t index) const {
    if (index < 0) {
        return index / tile_size;
    }
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(index) >> tile_shift);
}

std::int32_t Terrain::tile_offset(std::int32_t index) const {
    if (index < 0) {
        return index % tile_size;
    }
    return tile_mask & index;
}

float Terrain::world_coordinate(std::int32_t index, double spacing, double half_size) {
    return static_cast<float>(static_cast<double>(static_cast<float>(index)) * spacing - half_size);
}

std::uint8_t Terrain::diagonal_flip(std::int32_t x, std::int32_t z) const {
    auto const column = tile_offset(x);
    auto const row = tile_offset(z);
    return full_resolution_diagonal_flips[tile_size * row + column];
}

void const* terrain_tile_message_name() {
    static std::byte identifier{};
    return &identifier;
}

TerrainVertexPair Terrain::vertex_pair(std::int32_t x, std::int32_t z) const {
    struct Split {
        std::int32_t tile;
        std::int32_t local;
    };
    auto const split = [&](std::int32_t value) -> Split {
        if (value < 0) {
            return {.tile = value / tile_size, .local = value % tile_size};
        }
        return {.tile = static_cast<std::int32_t>(static_cast<std::uint32_t>(value) >> tile_shift), .local = tile_mask & value};
    };
    auto const column = split(x);
    auto const row = split(z);
    return {.tile = tile_count_z * column.tile + row.tile, .local = tile_size * column.local + row.local};
}

bool Terrain::grid_index_at(engine::GameObject const* object, engine::Vector3<float> const* position, TerrainGridIndex* index) const {
    if (object == nullptr) {
        return false;
    }
    GetTerrainTileEntityMessage message;
    if (!const_cast<engine::GameObject*>(object)->handle_message(&message)) {
        return false;
    }
    if (message.tile == nullptr) {
        return false;
    }
    if (message.tile->terrain != this) {
        return false;
    }
    auto const grid_x = static_cast<float>((half_size_x + static_cast<double>(position->x)) * inverse_vertex_spacing);
    auto const grid_z = static_cast<float>((half_size_z + static_cast<double>(-position->z)) * inverse_vertex_spacing);
    index->x = rounded_to_integer(grid_x);
    index->z = rounded_to_integer(grid_z);
    auto const last_offset = tile_vertex_count - 1;
    auto const bounded = [&](std::int32_t cell, std::int32_t origin) {
        auto const upper = origin + last_offset;
        auto const below_upper = cell < upper ? cell : upper;
        return cell > origin ? below_upper : origin;
    };
    index->x = bounded(index->x, message.tile->origin_x);
    index->z = bounded(index->z, message.tile->origin_z);
    return true;
}

float terrain_height_from_stored(std::int32_t stored) {
    return static_cast<float>(static_cast<double>(stored - HEIGHT_BIAS) * HEIGHT_STEP);
}

float Terrain::vertex_height(std::int32_t index) const {
    return static_cast<float>(static_cast<double>(vertices[index].height - HEIGHT_BIAS) * HEIGHT_STEP);
}

void Terrain::vertex_normal(TerrainGridIndex const& index, engine::Vector3<float>& normal, engine::Vector3<float>* tangent) const {
    auto const center = vertex_count_z * index.x + index.z;
    auto const lower_x = index.x > 0 ? vertex_count_z * (index.x - 1) + index.z : center;
    auto const upper_x = index.x < vertex_count_x - 1 ? center + vertex_count_z : center;
    auto const lower_z = index.z > 0 ? center - 1 : center;
    auto const upper_z = index.z < vertex_count_z - 1 ? center + 1 : center;
    auto const height_difference_x = vertex_height(lower_x) - vertex_height(upper_x);
    auto const height_difference_z = vertex_height(upper_z) - vertex_height(lower_z);
    auto const slope_x = static_cast<float>(static_cast<double>(height_difference_x) * inverse_vertex_spacing);
    auto const slope_z = static_cast<float>(static_cast<double>(height_difference_z) * inverse_vertex_spacing);
    auto const length = std::sqrt(slope_x * slope_x + 4.0f + slope_z * slope_z);
    if (length < 0x1p-22f) {
        normal = {};
    } else {
        auto const inverse_length = 1 / length;
        normal = {.x = slope_x * inverse_length, .y = inverse_length + inverse_length, .z = slope_z * inverse_length};
    }
    if (tangent == nullptr) {
        return;
    }
    auto const remaining = 1 - normal.x * normal.x;
    *tangent = {.x = std::sqrt(remaining < 0 ? 0.0f : remaining), .y = -normal.x, .z = 0};
}

void Terrain::triangle_at(float x, float z, std::array<engine::Vector3<float>, 3>& corners, std::array<TerrainGridIndex, 3>& indices) const {
    auto const grid_x = static_cast<float>((half_size_x + static_cast<double>(x)) * inverse_vertex_spacing);
    auto const grid_z = static_cast<float>(inverse_vertex_spacing * (half_size_z - static_cast<double>(z)));
    auto const last_x = vertex_count_x - 1;
    auto const last_z = vertex_count_z - 1;
    auto lower_x = clamped_index(static_cast<std::int32_t>(std::floor(grid_x)), last_x);
    auto lower_z = clamped_index(static_cast<std::int32_t>(std::floor(grid_z)), last_z);
    auto const tile_x = lower_x == last_x ? tile_count_x - 1 : tile_coordinate(lower_x);
    auto const tile_z = lower_z == last_z ? tile_count_z - 1 : tile_coordinate(lower_z);
    auto const flags = tiles[tile_count_z * tile_x + tile_z]->resolution_flags;
    auto const half_resolution = (flags & HALF_RESOLUTION_TILE) != 0;
    auto const step = half_resolution ? 2 : 1;
    auto upper_x = last_x;
    auto upper_z = last_z;
    float fraction_x = 1;
    float fraction_z = 1;
    if (half_resolution) {
        lower_x &= ~1;
        lower_z &= ~1;
    }
    if (lower_x + step < vertex_count_x) {
        auto const offset = grid_x - static_cast<float>(lower_x);
        fraction_x = engine::clamp_to_unit_interval(half_resolution ? offset * 0.5f : offset);
        upper_x = lower_x + step;
    } else {
        lower_x = vertex_count_x - 1 - step;
    }
    if (lower_z + step < vertex_count_z) {
        auto const offset = grid_z - static_cast<float>(lower_z);
        fraction_z = engine::clamp_to_unit_interval(half_resolution ? offset * 0.5f : offset);
        upper_z = lower_z + step;
    } else {
        lower_z = vertex_count_z - 1 - step;
    }
    auto flip_x = tile_offset(lower_x);
    auto flip_z = tile_offset(lower_z);
    if (half_resolution) {
        flip_x /= 2;
        flip_z /= 2;
    }
    auto const lower_world_x = world_coordinate(lower_x, vertex_spacing, half_size_x);
    auto const lower_world_z = -world_coordinate(lower_z, vertex_spacing, half_size_z);
    auto const upper_world_x = world_coordinate(upper_x, vertex_spacing, half_size_x);
    auto const upper_world_z = -world_coordinate(upper_z, vertex_spacing, half_size_z);
    auto const flip_width = half_resolution ? tile_size / 2 : tile_size;
    auto const& flips = half_resolution ? half_resolution_diagonal_flips : full_resolution_diagonal_flips;
    auto const flipped = flips[flip_width * flip_z + flip_x] == 1;
    auto const corner = [&](std::size_t slot, std::int32_t corner_x, std::int32_t corner_z, float world_x, float world_z) {
        corners[slot] = {.x = world_x, .y = vertex_height(vertex_count_z * corner_x + corner_z), .z = world_z};
        indices[slot] = {.x = corner_x, .z = corner_z};
    };
    if (flipped) {
        if (fraction_x > fraction_z) {
            corner(0, lower_x, lower_z, lower_world_x, lower_world_z);
            corner(1, upper_x, lower_z, upper_world_x, lower_world_z);
        } else {
            corner(0, lower_x, upper_z, lower_world_x, upper_world_z);
            corner(1, lower_x, lower_z, lower_world_x, lower_world_z);
        }
        corner(2, upper_x, upper_z, upper_world_x, upper_world_z);
        return;
    }
    if (fraction_z > 1 - fraction_x) {
        corner(0, upper_x, upper_z, upper_world_x, upper_world_z);
        corner(1, lower_x, upper_z, lower_world_x, upper_world_z);
    } else {
        corner(0, lower_x, upper_z, lower_world_x, upper_world_z);
        corner(1, lower_x, lower_z, lower_world_x, lower_world_z);
    }
    corner(2, upper_x, lower_z, upper_world_x, lower_world_z);
}

void Terrain::height_and_normal_at(engine::Vector3<float>& point, engine::Vector3<float>& normal, bool smooth_normal) const {
    auto const limit_x = static_cast<float>(half_size_x);
    auto const below_limit_x = point.x < limit_x ? point.x : limit_x;
    auto const x = point.x > -limit_x ? below_limit_x : -limit_x;
    auto const limit_z = static_cast<float>(half_size_z);
    auto const below_limit_z = point.z < limit_z ? point.z : limit_z;
    auto const z = point.z > -limit_z ? below_limit_z : -limit_z;
    std::array<engine::Vector3<float>, 3> corners;
    std::array<TerrainGridIndex, 3> indices;
    triangle_at(x, z, corners, indices);
    engine::Plane<float> plane;
    plane.set_from_points(corners[0], corners[1], corners[2], true);
    point.y = (-plane.normal.x * x - plane.offset - plane.normal.z * z) / plane.normal.y;
    if (!smooth_normal) {
        normal = plane.normal;
        return;
    }
    std::array<engine::Vector3<float>, 3> corner_normals;
    for (std::size_t slot = 0; slot < corner_normals.size(); ++slot) {
        vertex_normal(indices[slot], corner_normals[slot], nullptr);
    }
    interpolate_vertex_normals(corners[0], corners[1], corners[2], plane, point, corner_normals[0], corner_normals[1], corner_normals[2], normal);
    normal = engine::normalized(normal);
}

void Terrain::terrain_vertex(std::int32_t x, std::int32_t z, engine::Vertex& vertex, bool position_only) const {
    vertex.position.x = static_cast<float>(static_cast<double>(x) * vertex_spacing - half_size_x);
    vertex.position.y = vertices[vertex_count_z * x + z].decoded_height();
    vertex.position.z = static_cast<float>(half_size_z - static_cast<double>(z) * vertex_spacing);
    if (position_only) {
        return;
    }
    vertex_normal({.x = x, .z = z}, vertex.normal, nullptr);
    vertex.color = 0xffffffff;
    vertex.texture_coordinates[0] = {.x = vertex.position.x, .y = -vertex.position.z};
    vertex.texture_coordinates[1] = {};
}

float Terrain::height_at(float x, float z, engine::Vector3<float>* normal) const {
    auto const grid_x = static_cast<float>((half_size_x + static_cast<double>(x)) * inverse_vertex_spacing);
    auto const grid_z = static_cast<float>(inverse_vertex_spacing * (half_size_z - static_cast<double>(z)));
    auto const last_x = vertex_count_x - 1;
    auto const last_z = vertex_count_z - 1;
    auto const floored_x = static_cast<std::int32_t>(std::floor(grid_x));
    auto const floored_z = static_cast<std::int32_t>(std::floor(grid_z));
    auto const lower_x = floored_x > 0 ? (floored_x < last_x ? floored_x : last_x) : 0;
    auto const lower_z = floored_z > 0 ? (floored_z < last_z ? floored_z : last_z) : 0;
    auto const upper_x = lower_x + 1 >= last_x ? last_x : lower_x + 1;
    auto const upper_z = lower_z + 1 >= last_z ? last_z : lower_z + 1;
    auto const lower_x_float = static_cast<float>(lower_x);
    auto const upper_x_float = static_cast<float>(upper_x);
    auto const lower_z_float = static_cast<float>(lower_z);
    auto const upper_z_float = static_cast<float>(upper_z);
    auto const fraction_x = grid_x <= lower_x_float ? 0.0f : (grid_x >= upper_x_float ? 1.0f : grid_x - lower_x_float);
    auto const fraction_z = grid_z <= lower_z_float ? 0.0f : (grid_z >= upper_z_float ? 1.0f : grid_z - lower_z_float);
    auto const height_lower_lower = vertex_height(lower_x * vertex_count_z + lower_z);
    auto const height_upper_lower = vertex_height(upper_x * vertex_count_z + lower_z);
    auto const height_lower_upper = vertex_height(lower_x * vertex_count_z + upper_z);
    auto const height_upper_upper = vertex_height(upper_x * vertex_count_z + upper_z);
    if (normal != nullptr) {
        auto const spacing = static_cast<float>(vertex_spacing);
        auto const negated_spacing = -spacing;
        auto const zero = spacing - spacing;
        engine::Vector3<float> first_left = {.x = zero, .y = height_upper_lower - height_upper_upper, .z = spacing + 0.0f};
        engine::Vector3<float> first_right = {.x = spacing, .y = height_upper_lower - height_lower_lower, .z = 0.0f};
        engine::cross_dispatched(first_left, first_right, *normal);
        engine::Vector3<float> second_left = {.x = 0.0f, .y = height_lower_upper - height_lower_lower, .z = negated_spacing};
        engine::Vector3<float> second_right = {.x = 0.0f - spacing, .y = height_lower_upper - height_upper_upper, .z = zero};
        engine::Vector3<float> second;
        engine::cross_dispatched(second_left, second_right, second);
        auto const sum_z = second.z + normal->z;
        auto const sum_x = second.x + normal->x;
        auto const sum_y = second.y + normal->y;
        auto const partial = sum_x * sum_x + sum_y * sum_y;
        auto const squared = sum_z * sum_z + partial;
        auto const inverse = engine::fast_inverse_square_root(squared);
        normal->x = sum_x * inverse;
        normal->y = sum_y * inverse;
        normal->z = sum_z * inverse;
    }
    auto const complement_x = 1.0f - fraction_x;
    auto const lower_row = height_lower_lower * complement_x + fraction_x * height_upper_lower;
    auto const upper_row = height_lower_upper * complement_x + fraction_x * height_upper_upper;
    return lower_row * (1.0f - fraction_z) + fraction_z * upper_row;
}

std::int32_t dominant_layer_from_weights(std::array<std::uint32_t, 3> const& layer_weights) {
    std::array<std::uint32_t, 8> sums = {};
    for (auto const weights : layer_weights) {
        for (std::uint32_t layer = 0; layer < 8; ++layer) {
            sums[layer] += (weights >> (layer * 4)) & 0xf;
        }
    }
    std::int32_t best = 0;
    for (std::int32_t layer = 1; layer < 8; ++layer) {
        if (sums[layer] > sums[best]) {
            best = layer;
        }
    }
    return best;
}

float Terrain::clamped_to_half_size(float value, double half_size) {
    auto const limit = static_cast<float>(half_size);
    auto const below_limit = value < limit ? value : limit;
    return value > -limit ? below_limit : -limit;
}

std::int32_t Terrain::dominant_layer_at(float x, float z) const {
    std::array<engine::Vector3<float>, 3> corners;
    std::array<TerrainGridIndex, 3> indices;
    triangle_at(clamped_to_half_size(x, half_size_x), clamped_to_half_size(z, half_size_z), corners, indices);
    return dominant_layer_of_indices(indices);
}

std::int32_t Terrain::dominant_layer_of_indices(std::array<TerrainGridIndex, 3> const& indices) const {
    return dominant_layer_from_weights({vertices[vertex_count_z * indices[0].x + indices[0].z].layer_weights,
                              vertices[vertex_count_z * indices[1].x + indices[1].z].layer_weights,
                              vertices[vertex_count_z * indices[2].x + indices[2].z].layer_weights});
}

bool Terrain::is_area_unoccupied(float x, float z, float radius) const {
    auto const grid_x_low = static_cast<float>((half_size_x + static_cast<double>(x - radius)) * inverse_vertex_spacing);
    auto const tile_x_low = static_cast<float>(inverse_tile_size * static_cast<double>(grid_x_low));
    auto const tile_index_x_low = static_cast<std::int32_t>(std::floor(tile_x_low));
    if (tile_index_x_low < 0) {
        return false;
    }
    auto const grid_z_low = static_cast<float>(inverse_vertex_spacing * (half_size_z - static_cast<double>(z + radius)));
    auto const tile_z_low = static_cast<float>(inverse_tile_size * static_cast<double>(grid_z_low));
    auto const tile_index_z_low = static_cast<std::int32_t>(std::floor(tile_z_low));
    if (tile_index_z_low < 0) {
        return false;
    }
    auto const grid_x_high = static_cast<float>((half_size_x + static_cast<double>(x + radius)) * inverse_vertex_spacing);
    auto const tile_x_high = static_cast<float>(inverse_tile_size * static_cast<double>(grid_x_high));
    auto const tile_index_x_high = static_cast<std::int32_t>(std::floor(tile_x_high));
    if (tile_count_x <= tile_index_x_high) {
        return false;
    }
    auto const grid_z_high = static_cast<float>(inverse_vertex_spacing * (half_size_z - static_cast<double>(z - radius)));
    auto const tile_z_high = static_cast<float>(inverse_tile_size * static_cast<double>(grid_z_high));
    auto const tile_index_z_high = static_cast<std::int32_t>(std::floor(tile_z_high));
    if (tile_count_z <= tile_index_z_high) {
        return false;
    }
    auto const tile_at = [&](std::int32_t tile_x, std::int32_t tile_z) -> TerrainTile const& { return *tiles[tile_count_z * tile_x + tile_z]; };
    auto const carved = [&](std::int32_t tile_x, std::int32_t tile_z) { return tile_at(tile_x, tile_z).is_intersect_mode(); };
    auto const as_float = [](std::int32_t value) { return static_cast<float>(value); };
    auto const x0 = tile_index_x_low;
    auto const z0 = tile_index_z_low;
    auto const x1 = tile_index_x_high;
    auto const z1 = tile_index_z_high;
    if (x0 == x1 && z0 == z1) {
        if (carved(x0, z0) && tile_at(x0, z0).occupancy_overlaps(tile_x_low - as_float(x0), tile_z_low - as_float(z0), tile_x_high - as_float(x0), tile_z_high - as_float(z0))) {
            return false;
        }
    } else if (x0 == x1) {
        if (carved(x0, z0) && tile_at(x0, z0).occupancy_overlaps(tile_x_low - as_float(x0), tile_z_low - as_float(z0), tile_x_high - as_float(x0), 1.0f)) {
            return false;
        }
        if (carved(x0, z1) && tile_at(x0, z1).occupancy_overlaps(tile_x_low - as_float(x0), 0.0f, tile_x_high - as_float(x0), tile_z_high - as_float(z1))) {
            return false;
        }
    } else if (z0 == z1) {
        if (carved(x0, z0) && tile_at(x0, z0).occupancy_overlaps(tile_x_low - as_float(x0), tile_z_low - as_float(z0), 1.0f, tile_z_high - as_float(z0))) {
            return false;
        }
        if (carved(x1, z0) && tile_at(x1, z0).occupancy_overlaps(0.0f, tile_z_low - as_float(z0), tile_x_high - as_float(x1), tile_z_high - as_float(z0))) {
            return false;
        }
    } else {
        if (carved(x0, z0) && tile_at(x0, z0).occupancy_overlaps(tile_x_low - as_float(x0), tile_z_low - as_float(z0), 1.0f, 1.0f)) {
            return false;
        }
        if (carved(x1, z0) && tile_at(x1, z0).occupancy_overlaps(0.0f, tile_z_low - as_float(z0), tile_x_high - as_float(x1), 1.0f)) {
            return false;
        }
        if (carved(x0, z1) && tile_at(x0, z1).occupancy_overlaps(tile_x_low - as_float(x0), 0.0f, 1.0f, tile_z_high - as_float(z1))) {
            return false;
        }
        if (carved(x1, z1) && tile_at(x1, z1).occupancy_overlaps(0.0f, 0.0f, tile_x_high - as_float(x1), tile_z_high - as_float(z1))) {
            return false;
        }
    }
    if (owner_park == nullptr || !owner_park->paths->has_hidden_terrain()) {
        return true;
    }
    auto const tile_z_first = z0 < z1 ? z0 : z1;
    auto const tile_z_last = z0 > z1 ? z0 : z1;
    auto const tile_x_first = x0 < x1 ? x0 : x1;
    auto const tile_x_last = x0 > x1 ? x0 : x1;
    bool any_hidden_tile = false;
    for (auto tile_z = tile_z_first; !any_hidden_tile; ++tile_z) {
        for (auto tile_x = tile_x_first; tile_x != tile_x_last + 1 && !any_hidden_tile; ++tile_x) {
            any_hidden_tile = owner_park->paths->tile_hidden(tile_count_z * tile_x + tile_z);
        }
        if (tile_z == tile_z_last) {
            break;
        }
    }
    if (!any_hidden_tile) {
        return true;
    }
    auto const grid_x_a = static_cast<std::int32_t>(std::floor(grid_x_low));
    auto const grid_z_a = static_cast<std::int32_t>(std::floor(grid_z_low));
    auto const grid_x_b = static_cast<std::int32_t>(std::floor(grid_x_high));
    auto const grid_z_b = static_cast<std::int32_t>(std::floor(grid_z_high));
    auto const first_z = grid_z_a < grid_z_b ? grid_z_a : grid_z_b;
    auto const last_z = grid_z_a > grid_z_b ? grid_z_a : grid_z_b;
    auto const first_x = grid_x_a < grid_x_b ? grid_x_a : grid_x_b;
    auto const last_x = grid_x_a > grid_x_b ? grid_x_a : grid_x_b;
    struct Split {
        std::int32_t tile;
        std::int32_t local;
    };
    auto const split = [&](std::int32_t value) -> Split {
        if (value < 0) {
            return {.tile = value / tile_size, .local = value % tile_size};
        }
        return {.tile = static_cast<std::int32_t>(static_cast<std::uint32_t>(value) >> tile_shift), .local = tile_mask & value};
    };
    for (auto z_cell = first_z;; ++z_cell) {
        for (auto x_cell = first_x; x_cell != last_x + 1; ++x_cell) {
            auto const column = split(x_cell);
            auto const row = split(z_cell);
            TerrainVertexPair const pair = {.tile = tile_count_z * column.tile + row.tile, .local = tile_size * column.local + row.local};
            if (owner_park->paths->vertex_hidden(pair)) {
                return false;
            }
        }
        if (z_cell == last_z) {
            break;
        }
    }
    return true;
}

void Terrain::place_on_surface(engine::Vector3<float>& position, engine::Vector3<float>& angles, bool compute_angles) const {
    auto const x = clamped_to_half_size(position.x, half_size_x);
    auto const z = clamped_to_half_size(position.z, half_size_z);
    std::array<engine::Vector3<float>, 3> corners;
    std::array<TerrainGridIndex, 3> indices;
    triangle_at(x, z, corners, indices);
    engine::Plane<float> plane;
    plane.set_from_points(corners[0], corners[1], corners[2], true);
    position.y = (-plane.normal.x * x - plane.offset - plane.normal.z * z) / plane.normal.y;
    if (!compute_angles) {
        return;
    }
    engine::Matrix4x3rm<float> rotation;
    rotation.set_rotation_around_y(-angles.y);
    auto const rotated = rotation.rotate_vector(plane.normal);
    angles.x = std::atan2(rotated.z, rotated.y);
    angles.z = std::atan2(-rotated.x, rotated.y);
}

bool Terrain::update_water_visibility(engine::ViewState const& view) const {
    auto const hidden = [&] {
        if (!(view.camera_position.y > 0)) {
            return false;
        }
        auto const direction = view.camera.rotate_vector({.x = 0.0f, .y = 0.0f, .z = -1.0f});
        if (!(direction.y > 0)) {
            return false;
        }
        auto maximum = view.secondary_tangents.x;
        maximum = maximum < view.secondary_tangents.y ? view.secondary_tangents.y : maximum;
        maximum = maximum < view.secondary_tangents.z ? view.secondary_tangents.z : maximum;
        maximum = maximum < view.secondary_tangents.w ? view.secondary_tangents.w : maximum;
        auto const bound = maximum * 1.41421354f;
        auto const horizontal = std::sqrt(direction.x * direction.x + direction.z * direction.z);
        return direction.y / horizontal > bound;
    }();
    water_visible = false;
    if (hidden) {
        return false;
    }
    for (std::int32_t z = 0; z < tile_count_z; ++z) {
        for (std::int32_t x = 0; x < tile_count_x; ++x) {
            auto const& tile = *tiles[tile_count_z * x + z];
            if ((tile.resolution_flags & 0x4) == 0) {
                continue;
            }
            auto plane_mask = view.active_plane_mask;
            if (view.intersects_axis_aligned_box(tile.water_box, plane_mask)) {
                water_visible = true;
                return true;
            }
        }
    }
    return false;
}

void Terrain::interpolate_half_resolution_vertices() {
    for (auto const& tile_pointer : tiles) {
        auto& tile = *tile_pointer;
        auto const flags = tile.resolution_flags;
        if ((flags & DIRTY_TILE) == 0) {
            continue;
        }
        tile.resolution_flags = static_cast<std::uint8_t>(flags & ~DIRTY_TILE);
        if ((flags & HALF_RESOLUTION_TILE) == 0) {
            continue;
        }
        auto const count = tile_vertex_count;
        for (std::int32_t row = 0; row < count; ++row) {
            for (std::int32_t column = 0; column < count; ++column) {
                auto const odd_column = (column & 1) != 0;
                auto const odd_row = (row & 1) != 0;
                if (!odd_column && !odd_row) {
                    continue;
                }
                auto& grid = *tile.terrain;
                auto& grid_vertices = grid.vertices;
                auto const width = grid.vertex_count_z;
                auto const x = tile.origin_x + column;
                auto const z = tile.origin_z + row;
                auto& target = grid_vertices[z + width * x];
                if (odd_column && odd_row) {
                    target.interpolate_from_corners(grid_vertices[width * (x - 1) + z - 1], grid_vertices[width * (x + 1) + z - 1],
                                                    grid_vertices[width * (x - 1) + z + 1], grid_vertices[width * (x + 1) + z + 1]);
                } else if (odd_row) {
                    target.interpolate_from_pair(grid_vertices[width * x + z - 1], grid_vertices[width * x + z + 1]);
                } else {
                    target.interpolate_from_pair(grid_vertices[width * (x - 1) + z], grid_vertices[width * (x + 1) + z]);
                }
            }
        }
    }
}

struct TileSplit {
    std::int32_t tile = 0;
    std::int32_t offset = 0;
};

TileSplit Terrain::split_grid_index(std::int32_t index) const {
    if (index < 0) {
        auto const tile = index / tile_size;
        return {.tile = tile, .offset = index - tile * tile_size};
    }
    return {.tile = static_cast<std::int32_t>(static_cast<std::uint32_t>(index) >> tile_shift), .offset = tile_mask & index};
}

std::int32_t Terrain::tile_vertex_index(std::int32_t offset_x, std::int32_t offset_z) const {
    return tile_vertex_indices[tile_vertex_count * offset_x + offset_z];
}

void Terrain::tiles_of_vertex(std::int32_t x, std::int32_t z, std::array<TerrainTile*, 4>& containing_tiles,
                                std::array<std::int32_t, 4>& vertex_indices) const {
    auto split_x = split_grid_index(x);
    auto split_z = split_grid_index(z);
    auto const previous_x = split_grid_index(x - 1);
    auto const previous_z = split_grid_index(z - 1);
    if (split_x.tile == tile_count_x) {
        split_x.tile -= 1;
        split_x.offset = tile_size;
    }
    if (split_z.tile == tile_count_z) {
        split_z.tile -= 1;
        split_z.offset = tile_size;
    }
    auto const previous_tile_x = previous_x.tile > 0 ? previous_x.tile : 0;
    auto const previous_offset_x = previous_x.offset >= 0 ? previous_x.offset : -1;
    auto const previous_tile_z = previous_z.tile > 0 ? previous_z.tile : 0;
    auto const previous_offset_z = previous_z.offset >= 0 ? previous_z.offset : -1;
    auto const row = tile_count_z * split_x.tile;
    containing_tiles[0] = tiles[split_z.tile + row].get();
    auto const same_x = split_x.tile == previous_tile_x;
    auto const same_z = split_z.tile == previous_tile_z;
    if (same_x && same_z) {
        containing_tiles[1] = nullptr;
        containing_tiles[2] = nullptr;
        containing_tiles[3] = nullptr;
        vertex_indices[0] = tile_vertex_index(split_x.offset, split_z.offset);
        vertex_indices[1] = -1;
        vertex_indices[2] = -1;
        vertex_indices[3] = -1;
        return;
    }
    if (!same_x && same_z) {
        containing_tiles[1] = tiles[tile_count_z * previous_tile_x + split_z.tile].get();
        containing_tiles[2] = nullptr;
        containing_tiles[3] = nullptr;
        vertex_indices[0] = tile_vertex_index(split_x.offset, split_z.offset);
        vertex_indices[1] = tile_vertex_index(previous_offset_x + 1, split_z.offset);
        vertex_indices[2] = -1;
        vertex_indices[3] = -1;
        return;
    }
    if (same_x) {
        containing_tiles[1] = tiles[row + previous_tile_z].get();
        containing_tiles[2] = nullptr;
        containing_tiles[3] = nullptr;
        vertex_indices[0] = tile_vertex_index(split_x.offset, split_z.offset);
        vertex_indices[1] = tile_vertex_index(split_x.offset, previous_offset_z + 1);
        vertex_indices[2] = -1;
        vertex_indices[3] = -1;
        return;
    }
    containing_tiles[1] = tiles[row + previous_tile_z].get();
    auto const previous_row = tile_count_z * previous_tile_x;
    containing_tiles[2] = tiles[split_z.tile + previous_row].get();
    containing_tiles[3] = tiles[previous_row + previous_tile_z].get();
    vertex_indices[0] = tile_vertex_index(split_x.offset, split_z.offset);
    vertex_indices[1] = tile_vertex_index(split_x.offset, previous_offset_z + 1);
    vertex_indices[2] = tile_vertex_index(previous_offset_x + 1, split_z.offset);
    vertex_indices[3] = tile_vertex_index(previous_offset_x + 1, previous_offset_z + 1);
}

void Terrain::normalize_layer_weights(TerrainVertex& vertex, std::uint8_t const* intensities) const {
    std::array<std::uint8_t, 8> levels;
    for (std::uint32_t layer = 0; layer < levels.size(); ++layer) {
        levels[layer] = intensities != nullptr ? std::min<std::uint8_t>(intensities[layer], 15)
                                               : static_cast<std::uint8_t>((vertex.layer_weights >> (layer * 4)) & 0xf);
    }
    auto const used = static_cast<std::uint32_t>(layer_count);
    std::fill(levels.begin() + used, levels.end(), 0);
    if (used >= 5) {
        while (std::count_if(levels.begin(), levels.begin() + used, [](std::uint8_t level) { return level != 0; }) >= 5) {
            std::uint8_t smallest = 0;
            std::int32_t smallest_layer = -1;
            for (std::uint32_t layer = 0; layer < used; ++layer) {
                auto const level = levels[layer];
                if (level == 0 || (smallest_layer != -1 && level > smallest)) {
                    continue;
                }
                smallest = level;
                smallest_layer = static_cast<std::int32_t>(layer);
            }
            levels[static_cast<std::size_t>(smallest_layer)] = 0;
        }
    }
    std::uint32_t total = 0;
    for (std::uint32_t layer = 0; layer < used; ++layer) {
        total += levels[layer];
    }
    if (total == 0) {
        levels[0] = 15;
    } else if (total > 15) {
        for (std::uint32_t layer = 0; total > 15; layer = layer + 1 == used ? 0 : layer + 1) {
            if (levels[layer] != 0) {
                --levels[layer];
                --total;
            }
        }
    } else {
        for (std::uint32_t layer = 0; total < 15; layer = layer + 1 == used ? 0 : layer + 1) {
            if (levels[layer] != 0 && levels[layer] < 15) {
                ++levels[layer];
                ++total;
            }
        }
    }
    auto current = vertex.layer_weights;
    for (std::uint32_t layer = 0; layer < levels.size(); ++layer) {
        if (levels[layer] == 0) {
            vertex.manual_layer_flags = static_cast<std::uint8_t>(vertex.manual_layer_flags & ~(1u << layer));
        }
        vertex.store_layer_weight(current, levels[layer], layer * 4);
    }
}

void Terrain::extend_lower_bound(std::int32_t& bound, std::int32_t value) {
    if (bound == -1 || value < bound) {
        bound = value;
    }
}

void Terrain::extend_upper_bound(std::int32_t& bound, std::int32_t value) {
    if (bound == -1 || value >= bound) {
        bound = value + 1;
    }
}

void Terrain::process_changed_vertices() {
    auto use_existing_weights = true;
    if (layer_count >= 1) {
        if (texture_layers[0].autopaint_enabled != 0) {
            use_existing_weights = false;
        } else {
            auto const count = static_cast<std::int64_t>(layer_count);
            std::int64_t layer = 1;
            while (layer != count && texture_layers[static_cast<std::size_t>(layer)].autopaint_enabled == 0) {
                ++layer;
            }
            use_existing_weights = layer >= count;
        }
    }
    auto const count = vertex_count;
    if (count < 1) {
        return;
    }
    for (std::int64_t index = 0; index < count; ++index) {
        auto const vertex_flags = vertices[index].flags;
        if ((vertex_flags & 0x1e) == 0) {
            continue;
        }
        auto const width = vertex_count_z;
        auto const x = static_cast<std::int32_t>(index) / width;
        auto const z = static_cast<std::int32_t>(index) - x * width;
        std::array<TerrainTile*, 4> containing_tiles;
        std::array<std::int32_t, 4> vertex_indices;
        tiles_of_vertex(x, z, containing_tiles, vertex_indices);
        auto const moved = (vertex_flags & HEIGHT_CHANGED) != 0;
        if (moved) {
            state_flags |= TerrainState::normal_maps_dirty;
            extend_lower_bound(dirty_min_x, x);
            extend_lower_bound(dirty_min_z, z);
            extend_upper_bound(dirty_max_x, x);
            extend_upper_bound(dirty_max_z, z);
        }
        auto& vertex = vertices[x * width + z];
        if (use_existing_weights || (vertex_flags & 0x8) == 0) {
            normalize_layer_weights(vertex, nullptr);
        } else {
            auto const center = vertices[x * width + z].decoded_height();
            std::array<float, 4> neighbors;
            neighbors[0] = x - 1 >= 0 ? vertices[vertex_count_z * (x - 1) + z].decoded_height() : center;
            neighbors[1] = x < vertex_count_x - 1 ? vertices[vertex_count_z * x + vertex_count_z + z].decoded_height() : center;
            neighbors[2] = z != 0 ? vertices[z + vertex_count_z * x - 1].decoded_height() : center;
            neighbors[3] = z < vertex_count_z - 1 ? vertices[z + vertex_count_z * x + 1].decoded_height() : center;
            auto const world_x = static_cast<float>(static_cast<double>(static_cast<float>(x)) * vertex_spacing - half_size_x);
            auto const world_z = -static_cast<float>(static_cast<double>(static_cast<float>(z)) * vertex_spacing - half_size_z);
            std::array<std::uint8_t, 8> intensities{};
            std::array<bool, 8> manual_layers{};
            for (std::int32_t layer = 0; layer < layer_count; ++layer) {
                intensities[layer] = static_cast<std::uint8_t>((vertex.layer_weights >> (layer * 4)) & 0xf);
                manual_layers[layer] = intensities[layer] != 0 && (vertex.manual_layer_flags >> layer & 1u) != 0;
            }
            automatic_layer_weights(neighbors, manual_layers, intensities, world_x, center, world_z);
            normalize_layer_weights(vertex, intensities.data());
        }
        for (auto* tile : containing_tiles) {
            if (tile == nullptr) {
                break;
            }
            tile->resolution_flags = static_cast<std::uint8_t>(tile->resolution_flags | 0x2);
        }
    }
}

bool evaluate_automatic_layer_weights(std::size_t layer_count, AutomaticLayerLookup layer_values_at, void const* context, float* weights, float x,
                                      float height, float z, float slope) {
    for (std::size_t index = 0; index != layer_count; ++index) {
        auto const& layer = *layer_values_at.function(context, index);
        auto weight = 0.0f;
        if (layer.autopaint_enabled) {
            weight = layer.height_trapezoid.evaluate(height);
            if (weight > 0.0f) {
                weight *= layer.slope_trapezoid.evaluate(slope);
            }
            if (weight > 0.0f) {
                auto coverage = layer.strength_and_noise_strength[0];
                auto const noise_strength = layer.strength_and_noise_strength[1];
                if (noise_strength > 0.0f) {
                    auto noise = engine::unit_clamped(
                        0.5f - engine::value_noise_3d(layer.noise_scale * x, layer.noise_scale * z, static_cast<float>(index)) * 0.5f);
                    if (layer.noise_contrast != 1.0f) {
                        noise = engine::unit_clamped((noise - layer.noise_bias) * layer.noise_contrast + layer.noise_bias);
                    }
                    coverage *= engine::unit_clamped(1.0f - noise_strength * noise);
                }
                weight *= engine::unit_clamped(coverage);
            }
        }
        weights[index] = weight;
    }
    auto total = 0.0;
    for (std::size_t index = 0; index != layer_count; ++index) {
        total += weights[index];
    }
    if (total >= 0x1p-22) {
        for (std::size_t index = 0; index != layer_count; ++index) {
            weights[index] = static_cast<float>(weights[index] / total);
        }
        return true;
    }
    for (std::size_t index = 0; index != layer_count; ++index) {
        weights[index] = index == 0 ? 1.0f : 0.0f;
    }
    return false;
}

void Terrain::automatic_layer_weights(std::array<float, 4> const& neighbor_heights, std::array<bool, 8> const& manual_layers,
                                        std::array<std::uint8_t, 8>& intensities, float x, float height, float z) const {
    auto const count = std::min(static_cast<std::size_t>(layer_count), intensities.size());
    std::uint32_t manual_intensity = 0;
    for (std::size_t index = 0; index != count; ++index) {
        if (manual_layers[index]) {
            manual_intensity += intensities[index];
        }
    }
    if (manual_intensity > 14) {
        return;
    }
    auto steepest = std::fmax(std::fabs(neighbor_heights[0] - height), 0.0f);
    for (std::size_t index = 1; index < neighbor_heights.size(); ++index) {
        steepest = std::max(std::fabs(neighbor_heights[index] - height), steepest);
    }
    auto const slope = static_cast<float>(static_cast<double>(std::atan2(steepest, static_cast<float>(vertex_spacing))) * 57.29577951308232);
    if (count == 0) {
        return;
    }
    auto const layer_values_at = [](void const* terrain, std::size_t index) -> TerrainLayerValues const* {
        return &static_cast<Terrain const*>(terrain)->texture_layers[index];
    };
    std::array<float, 8> weights;
    if (!evaluate_automatic_layer_weights(count, {.function = layer_values_at}, this, weights.data(), x, height, z, slope)) {
        for (std::size_t index = 0; index != count; ++index) {
            if (texture_layers[index].autopaint_enabled && !manual_layers[index]) {
                intensities[index] = 0;
            }
        }
        return;
    }
    auto manual_weight_removed = false;
    for (std::size_t index = 0; index != count; ++index) {
        if (manual_layers[index] && weights[index] != 0.0f) {
            weights[index] = 0.0f;
            manual_weight_removed = true;
        }
    }
    if (manual_weight_removed) {
        auto total = 0.0;
        for (std::size_t index = 0; index != count; ++index) {
            if (!manual_layers[index]) {
                total += weights[index];
            }
        }
        if (total >= 0x1p-22) {
            for (std::size_t index = 0; index != count; ++index) {
                if (!manual_layers[index]) {
                    weights[index] = static_cast<float>(weights[index] / total);
                }
            }
        }
    }
    auto const free_intensity = static_cast<float>(15 - manual_intensity);
    for (std::size_t index = 0; index != count; ++index) {
        if (!manual_layers[index]) {
            intensities[index] = static_cast<std::uint8_t>(std::clamp(engine::round_to_integer(weights[index] * free_intensity), 0, 15));
        }
    }
}

std::int32_t Terrain::checked_tile_vertex(std::int32_t vertex_index) const {
    auto const tile_vertices = tile_vertex_count * tile_vertex_count;
    ASSERT(vertex_index >= 0 && tile_vertices > vertex_index);
    return tile_vertices;
}

TerrainVertexParents Terrain::checked_parents(std::int32_t slot, std::int32_t tile_vertices) const {
    auto const parents = tile_vertex_parents[slot];
    ASSERT(parents.first >= 0 && tile_vertices > parents.first && parents.second >= 0 && tile_vertices > parents.second);
    return parents;
}

bool TerrainTile::tile_vertex_attribute(engine::MeshAttributeType type, std::int32_t attribute, std::int32_t vertex_index, void* output) const {
    auto const& owner = *terrain;
    if (attribute == 0) {
        auto const tile_vertices = owner.checked_tile_vertex(vertex_index);
        auto const side = owner.tile_vertex_count;
        auto const local = owner.tile_vertex_grid_indices[static_cast<std::uint32_t>(vertex_index)];
        auto const row = local / side;
        auto const column = local - row * side;
        auto const slot = owner.tile_vertex_indices[row * side + column];
        auto const parents = owner.checked_parents(slot, tile_vertices);
        auto const own_global = owner.vertex_count_z * (origin_x + row) + (origin_z + column);
        auto const first_grid = grid_index_of_tile_vertex(parents.first);
        auto const second_grid = grid_index_of_tile_vertex(parents.second);
        auto const first_height = owner.vertices[owner.vertex_count_z * first_grid.x + first_grid.z].decoded_height();
        auto const second_height = owner.vertices[owner.vertex_count_z * second_grid.x + second_grid.z].decoded_height();
        auto const parent_height = (first_height + second_height) * 0.5f;
        auto const level = static_cast<float>(owner.tile_vertex_levels[slot]);
        auto const height_delta = parent_height - owner.vertices[own_global].decoded_height();
        auto* const values = static_cast<float*>(output);
        if (type == engine::MeshAttributeType::float2) {
            values[0] = level;
            values[1] = height_delta;
            return true;
        }
        if (type == engine::MeshAttributeType::float3) {
            values[0] = level;
            values[1] = height_delta;
            values[2] = level;
            return true;
        }
        ASSERT(type == engine::MeshAttributeType::float4);
        values[0] = level;
        values[1] = height_delta;
        values[2] = level;
        values[3] = level;
        return true;
    }
    if (static_cast<std::uint32_t>(attribute) <= 8) {
        ASSERT(type == engine::MeshAttributeType::packed_color);
        owner.checked_tile_vertex(vertex_index);
        auto const grid = grid_index_of_tile_vertex(vertex_index);
        auto const& vertex = owner.vertices[owner.vertex_count_z * grid.x + grid.z];
        store_level(output, layer_level(vertex.layer_weights, channel_shift(layer_channels[static_cast<std::size_t>(attribute - 1)])));
        return true;
    }
    if (static_cast<std::uint32_t>(attribute - 11) > 7) {
        return false;
    }
    ASSERT(type == engine::MeshAttributeType::packed_color);
    auto const tile_vertices = owner.checked_tile_vertex(vertex_index);
    auto const slot = owner.tile_vertex_indices[owner.tile_vertex_grid_indices[static_cast<std::uint32_t>(vertex_index)]];
    auto const parents = owner.checked_parents(slot, tile_vertices);
    auto const first_grid = grid_index_of_tile_vertex(parents.first);
    auto const second_grid = grid_index_of_tile_vertex(parents.second);
    auto const shift = channel_shift(layer_channels[static_cast<std::size_t>(attribute - 11)]);
    auto const first_level = layer_level(owner.vertices[owner.vertex_count_z * first_grid.x + first_grid.z].layer_weights, shift);
    auto const second_level = layer_level(owner.vertices[owner.vertex_count_z * second_grid.x + second_grid.z].layer_weights, shift);
    store_level(output, static_cast<std::uint8_t>((first_level + second_level) >> 1));
    return true;
}

engine::FootStepSoundSetup const* Terrain::layer_foot_step_sounds(std::int32_t layer) const {
    return foot_step_sound_setups[static_cast<std::uint32_t>(layer)].get();
}

engine::FaceList* TerrainTile::TileMesh::node_container() const {
    if (tile->is_intersect_mode()) {
        return &tile->intersect_mesh->face_list;
    }
    if ((tile->resolution_flags & HALF_RESOLUTION_TILE) != 0) {
        return &tile->terrain->level_one_face_list;
    }
    return &tile->terrain->level_zero_face_list;
}

void Terrain::remove_tiles_from_octree() {
    if (!has_flag(state_flags, TerrainState::tiles_in_octree)) {
        return;
    }
    for (auto const& tile : tiles) {
        ASSERT(tile != nullptr);
        tile->remove_from_octree();
    }
    state_flags &= ~TerrainState::tiles_in_octree;
}

void Terrain::add_tiles_to_octree() {
    if (has_flag(state_flags, TerrainState::tiles_in_octree)) {
        return;
    }
    for (auto const& tile : tiles) {
        ASSERT(tile->octree_node == nullptr);
        tile->add_to_octree();
    }
    state_flags |= TerrainState::tiles_in_octree;
}

namespace {

bool outside_edge(float distance) {
    return distance < -0x1p-22f;
}

void blend_normals(engine::Vector3<float> const& from, engine::Vector3<float> const& to, float weight, engine::Vector3<float>& normal) {
    auto const remaining = 1.0f - weight;
    normal.x = from.x * remaining + weight * to.x;
    normal.y = from.y * remaining + weight * to.y;
    normal.z = from.z * remaining + weight * to.z;
}
}

void interpolate_vertex_normals(engine::Vector3<float> const& first, engine::Vector3<float> const& second, engine::Vector3<float> const& third,
                                engine::Plane<float> const& plane, engine::Vector3<float> const& point, engine::Vector3<float> const& first_normal,
                                engine::Vector3<float> const& second_normal, engine::Vector3<float> const& third_normal,
                                engine::Vector3<float>& normal) {
    engine::Vector3<float> const above_first = {.x = first.x + plane.normal.x, .y = first.y + plane.normal.y, .z = first.z + plane.normal.z};
    engine::Vector3<float> const above_second = {.x = plane.normal.x + second.x, .y = plane.normal.y + second.y, .z = plane.normal.z + second.z};
    engine::Plane<float> first_edge;
    first_edge.set_from_points(first, second, above_first, true);
    engine::Plane<float> second_edge;
    second_edge.set_from_points(second, third, above_second, true);
    engine::Plane<float> third_edge;
    third_edge.set_from_points(third, first, above_first, true);
    auto const first_distance = engine::plane_distance(first_edge, point);
    auto const second_distance = engine::plane_distance(second_edge, point);
    auto const third_distance = engine::plane_distance(third_edge, point);
    auto const first_outside = outside_edge(first_distance);
    auto const second_outside = outside_edge(second_distance);
    auto const third_outside = outside_edge(third_distance);
    if (first_outside && second_outside && third_outside) {
        if (!engine::interpolate_triangle_attributes(&first, &second, &third, &plane.normal, &point, 3, &first_normal.x, &second_normal.x,
                                                   &third_normal.x, &normal.x)) {
            normal = plane.normal;
        }
        return;
    }
    if (!first_outside && !second_outside && third_outside) {
        normal = second_normal;
        return;
    }
    if (!third_outside && !second_outside && first_outside) {
        normal = third_normal;
        return;
    }
    if (!third_outside && !first_outside && second_outside) {
        normal = first_normal;
        return;
    }
    if (!first_outside && second_outside && third_outside) {
        auto const sum = second_distance + third_distance;
        if (!outside_edge(sum)) {
            normal = plane.normal;
            return;
        }
        blend_normals(first_normal, second_normal, third_distance / sum, normal);
        return;
    }
    if (!second_outside && first_outside && third_outside) {
        auto const sum = first_distance + third_distance;
        if (!outside_edge(sum)) {
            normal = plane.normal;
            return;
        }
        blend_normals(second_normal, third_normal, first_distance / sum, normal);
        return;
    }
    if (third_outside || !second_outside || !first_outside) {
        normal = plane.normal;
        return;
    }
    auto const sum = first_distance + second_distance;
    if (!outside_edge(sum)) {
        normal = plane.normal;
        return;
    }
    blend_normals(third_normal, first_normal, second_distance / sum, normal);
}

void TerrainVertex::set_height(float height) {
    store_height(encoded_height(height));
}

TerrainTile* Terrain::tile_at(std::int32_t index, bool& found) const {
    auto const tile_count = static_cast<std::int32_t>(tiles.size());
    found = index >= 0 && index < tile_count;
    if (!found) {
        return nullptr;
    }
    return tiles[index].get();
}

bool Terrain::select_marker_rectangle() {
    auto const first = first_selected_vertex();
    if (first == -1) {
        return false;
    }
    auto minimum_row = first / vertex_count_z;
    auto minimum_column = first - minimum_row * vertex_count_z;
    auto maximum_row = minimum_row;
    auto maximum_column = minimum_column;
    auto next = next_selected_vertex(first);
    while (next != -1) {
        auto const row = next / vertex_count_z;
        auto const column = next - row * vertex_count_z;
        auto const lower_row = row < minimum_row ? row : minimum_row;
        minimum_row = row > maximum_row ? minimum_row : lower_row;
        maximum_row = row > maximum_row ? row : maximum_row;
        auto const lower_column = column < minimum_column ? column : minimum_column;
        minimum_column = column > maximum_column ? minimum_column : lower_column;
        maximum_column = column > maximum_column ? column : maximum_column;
        next = next_selected_vertex(next);
    }
    if (minimum_row <= maximum_row && minimum_column <= maximum_column) {
        auto row = minimum_row;
        for (;;) {
            for (auto column = minimum_column; column != maximum_column + 1; ++column) {
                set_vertex_selected({.x = row, .z = column}, true);
            }
            if (row == maximum_row) {
                break;
            }
            ++row;
        }
    }
    return true;
}

void Terrain::update_edit_state() {
    auto selected = first_selected_vertex();
    while (selected != -1) {
        auto const row_length = vertex_count_z;
        auto const row = selected / row_length;
        auto const column = selected - row * row_length;
        set_vertex_selected({.x = row, .z = column}, false);
        selected = next_selected_vertex(selected);
    }
}

namespace {
constexpr std::size_t MAXIMUM_LAYERS = 8;
}

void Terrain::write_layers(engine::JobState& job, engine::XMLTagElement* root, engine::FilePath const& path) const {
    TerrainLayersSetupScope layers_scope;
    auto& layers_setup = layers_scope.setup;
    layers_setup.layer_count = layer_count;
    for (std::int32_t index = 0; index < layer_count; ++index) {
        ASSERT(static_cast<std::size_t>(index) < MAXIMUM_LAYERS);
        auto const& source = texture_layers[static_cast<std::size_t>(index)];
        auto& destination = layers_setup.layers[static_cast<std::size_t>(index)];
        destination.assign(source);
    }
    layers_setup.write(job, root, path);
    TerrainWaterSetupScope water_scope;
    auto& water_setup = water_scope.setup;
    water_setup.water.diffuse_texture.assign(water.diffuse_texture);
    water_setup.water.bump_texture.assign(water.bump_texture);
    water_setup.water.assign_values(water);
    water_setup.write(job, root, path);
}

void Terrain::footer_ground_height_range(bool flat, bool ignore_water_level, float* minimum, float* maximum, float x, float z, float size, float rotation) const {
    auto const half = size * 0.5f;
    auto const negative_half = -(size * 0.5f);
    std::array<engine::Vector3<float>, 4> corners;
    engine::Matrix4x3rm<float> placement;
    if (flat) {
        corners = {{
            {.x = 0, .y = 0, .z = negative_half},
            {.x = half, .y = 0, .z = 0},
            {.x = negative_half, .y = 0, .z = 0},
            {.x = 0, .y = 0, .z = half},
        }};
        placement.rows = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}};
    } else {
        corners = {{
            {.x = negative_half, .y = 0, .z = negative_half},
            {.x = half, .y = 0, .z = negative_half},
            {.x = half, .y = 0, .z = half},
            {.x = negative_half, .y = 0, .z = half},
        }};
        placement.set_rotation_around_y(-rotation);
    }
    placement.rows[0][3] = x;
    placement.rows[1][3] = 0;
    placement.rows[2][3] = z;
    std::array<float, 4> heights;
    for (std::size_t index = 0; index < corners.size(); ++index) {
        engine::Vector3<float> ground;
        engine::transform_point_matrix4x3rm_dispatched(placement, corners[index], ground);
        ground.y = 0;
        engine::Vector3<float> normal;
        height_and_normal_at(ground, normal, false);
        heights[index] = ground.y;
    }
    auto lowest = heights[1] < heights[0] ? heights[1] : heights[0];
    lowest = heights[2] < lowest ? heights[2] : lowest;
    lowest = heights[3] < lowest ? heights[3] : lowest;
    if (ignore_water_level) {
        auto highest = heights[1] > heights[0] ? heights[1] : heights[0];
        highest = heights[2] > highest ? heights[2] : highest;
        highest = heights[3] > highest ? heights[3] : highest;
        *minimum = lowest;
        *maximum = highest;
        return;
    }
    auto const fourth = std::max(heights[3], 0.0f);
    auto const third = std::max(heights[2], 0.0f);
    auto const second = std::max(heights[1], 0.0f);
    auto highest = std::max(heights[0], 0.0f);
    highest = second > highest ? second : highest;
    highest = third > highest ? third : highest;
    highest = fourth > highest ? fourth : highest;
    *minimum = lowest;
    *maximum = highest;
}

engine::Vector3<float> Terrain::footer_ground_position(bool flat, bool ignore_water_level, float x, float z, float size, float rotation, float height_offset) const {
    auto minimum = 0.0f;
    auto maximum = 0.0f;
    footer_ground_height_range(flat, ignore_water_level, &minimum, &maximum, x, z, size, rotation);
    return {.x = x, .y = maximum + height_offset, .z = z};
}

namespace {
constexpr std::uint8_t vertex_pending_flags = 0x12;

constexpr std::uint8_t tile_resolution_pending_flag = 0x8;

constexpr std::uint8_t tile_resolution_rebuild_flag = 0x10;

constexpr std::uint64_t COMPUTE_STEP_UNIT = 1;
}

void Terrain::compute(engine::JobState& job, Park* park) {
    ASSERT(owner_park == nullptr || owner_park == park);
    owner_park = park;
    if (has_flag(state_flags, TerrainState::computed)) {
        return;
    }
    auto step = job.begin_progress_step(0xb);
    step.set(COMPUTE_STEP_UNIT, "Compute Terrain");
    auto const vertex_count = static_cast<std::int64_t>(this->vertex_count);
    for (std::int64_t index = 0; index != vertex_count; ++index) {
        vertices[index].flags = static_cast<std::uint8_t>(vertices[index].flags | vertex_pending_flags);
    }
    for (auto const& tile : tiles) {
        auto& flags = tile->resolution_flags;
        if ((flags & tile_resolution_pending_flag) != 0) {
            flags = static_cast<std::uint8_t>(flags | tile_resolution_rebuild_flag);
        }
    }
    interpolate_half_resolution_vertices();
    process_changed_vertices();
    load_layer_foot_step_sounds();
    step.set(COMPUTE_STEP_UNIT, "Create Maps");
    create_maps(true);
    step.set(COMPUTE_STEP_UNIT, "Creating Water");
    create_water(job);
    step.set(7, "Creating Tiles");
    auto const tile_count = static_cast<std::uint64_t>(tiles.size());
    auto tiles_progress = job.begin_progress_step(tile_count);
    if (!tiles.empty()) {
        for (std::uint64_t index = 0; index != tile_count; ++index) {
            tiles_progress.set(COMPUTE_STEP_UNIT, nullptr);
            auto* const tile = tiles[index].get();
            tile->assign_layer_channels();
            tile->build(job);
        }
    }
    step.set(COMPUTE_STEP_UNIT, "Create Auto Plants");
    apply_changes(job, 1);
    state_flags |= TerrainState::computed;
}

namespace {
constexpr std::int32_t MAXIMUM_TILE_SIZE = 0x20;

constexpr std::int32_t EDGE_MASK_COUNT = 16;

constexpr std::uint8_t default_vertex_flags = 0x6;

constexpr auto first_water_program_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                                             engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                             engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::no_depth_write |
                                             engine::ShaderProgramOption::linear_shading | engine::ShaderProgramOption::linear_rgb_to_gamma;

constexpr auto cutout_water_program_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                                              engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                              engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::no_depth_write |
                                              engine::ShaderProgramOption::linear_shading | engine::ShaderProgramOption::linear_rgb_to_gamma |
                                              engine::ShaderProgramOption::double_sided;

constexpr auto second_pass_shader_flags = engine::ShaderFlag::screen_space | engine::ShaderFlag::float_color;
}

void Terrain::build_mesh_indices(TerrainIndexList& indices, std::int32_t level, std::uint32_t mask) {
    indices.clear();
    auto const size = tile_size;
    append_tile_interior_indices(indices, size, level);
    if ((mask & 1) != 0) {
        append_first_edge_transition_indices(indices, size, level);
    } else {
        append_first_edge_indices(indices, size, level);
    }
    if ((mask & 2) != 0) {
        append_second_edge_transition_indices(indices, size, level);
    } else {
        append_second_edge_indices(indices, size, level);
    }
    if ((mask & 4) != 0) {
        append_third_edge_transition_indices(indices, size, level);
    } else {
        append_third_edge_indices(indices, size, level);
    }
    if ((mask & 8) != 0) {
        append_fourth_edge_transition_indices(indices, size, level);
    } else {
        append_fourth_edge_indices(indices, size, level);
    }
    for (auto& index : indices) {
        index = tile_vertex_indices[index];
    }
    auto const cache_size = terrain_triangle_cache_size();
    if (cache_size > 0) {
        engine::tri_list_opt::optimize_terrain_triangle_order(cache_size, indices, "Terrain");
    }
}

namespace {
std::int32_t append_indices(Terrain& terrain, TerrainIndexList const& indices) {
    auto* const buffer = terrain.mesh_indices.get();
    auto const first_index = buffer->count;
    auto const added = static_cast<std::int64_t>(indices.size());
    ASSERT(static_cast<std::uint64_t>(static_cast<std::int64_t>(first_index) + added) < static_cast<std::uint64_t>(std::numeric_limits<std::int32_t>::max()));
    buffer->reserve_additional(static_cast<std::int32_t>(added));
    for (auto const index : indices) {
        terrain.mesh_indices->push_back(static_cast<std::uint16_t>(index));
    }
    return first_index;
}
}

engine::IndexSlice Terrain::slice_from_index(std::int32_t first_index) const {
    auto const end_index = mesh_indices->count;
    return {.buffer = mesh_indices.get(),
            .count = static_cast<std::uint32_t>(end_index - first_index),
            .first = static_cast<std::uint32_t>(first_index)};
}

namespace {
void append_shifted_variants(Terrain& terrain, std::vector<engine::IndexSlice>& table, std::int32_t entry, std::int32_t variants,
                             std::int32_t variant_offset, std::int32_t variant_stride) {
    for (std::int32_t variant = 1; variant != variants; ++variant) {
        auto const base = table[entry];
        auto const shift = variant_offset * variant;
        auto const first_index = terrain.mesh_indices->count;
        for (std::int32_t position = 0; position < static_cast<std::int32_t>(base.count); ++position) {
            auto* const buffer = terrain.mesh_indices.get();
            auto const value = buffer->indices[static_cast<std::int32_t>(base.first) + position];
            buffer->push_back(static_cast<std::uint16_t>(static_cast<std::int32_t>(value) + shift));
        }
        auto const target = static_cast<std::int32_t>(static_cast<std::uint32_t>(entry) + static_cast<std::uint32_t>(variant_stride * variant));
        table[target] = terrain.slice_from_index(first_index);
    }
}

void append_faces(engine::StandardFaceList& list, TerrainIndexList const& indices) {
    auto const old_count = list.face_count();
    auto const added = static_cast<std::int32_t>(indices.size() / 3);
    list.resize_faces(old_count + added, true);    for (std::int32_t position = 0; position < added; ++position) {
        auto* const face = list.face(old_count + position);
        auto const* const triangle = indices.data() + 3 * position;
        face->vertices = {triangle[0], triangle[1], triangle[2]};
    }
}
}

std::shared_ptr<engine::Shader> Terrain::create_water_shader(engine::JobState& job, engine::Material* material, engine::ShaderFlag flags) {
    engine::FilePath const directory;
    return engine::create_material_shader(job, material, directory, nullptr, &flags, 0);
}

void Terrain::build_slice_table(TerrainIndexList& indices, std::vector<engine::IndexSlice>& table, std::int32_t level_iterations, std::int32_t level_shift,
                                  std::int32_t variants, std::int32_t variant_offset, std::int32_t variant_stride, engine::JobProgressStep* progress) {
    for (std::int32_t level = 0; level < level_iterations; ++level) {
        for (std::int32_t mask = 0; mask != EDGE_MASK_COUNT; ++mask) {
            if (progress != nullptr) {
                progress->set(1, nullptr);
            }
            build_mesh_indices(indices, level + level_shift, static_cast<std::uint32_t>(mask));
            auto const first_index = append_indices(*this, indices);
            auto const entry = level * EDGE_MASK_COUNT + mask;
            table[entry] = slice_from_index(first_index);
            append_shifted_variants(*this, table, entry, variants, variant_offset, variant_stride);
        }
    }
}

void Terrain::build_collision_faces(TerrainIndexList& indices, std::int32_t level, engine::StandardFaceList& face_list) {
    build_mesh_indices(indices, level, 0);
    append_faces(face_list, indices);
}

void Terrain::initialize_vertices() {
    vertices.assign(static_cast<std::size_t>(vertex_count),
                    {.layer_weights = 0xfu, .height = 0x201f, .flags = default_vertex_flags});
}

void Terrain::initialize_vertex_tables() {
    auto const count = static_cast<std::size_t>(static_cast<std::uint32_t>(tile_vertex_count * tile_vertex_count));
    tile_vertex_levels.assign(count, 0);
    tile_vertex_parents.assign(count, {});
}

void Terrain::create_tiles(engine::JobState& job, std::int32_t border_width) {
    auto const tile_total = static_cast<std::int64_t>(tile_count_z) * tile_count_x;
    tiles.resize(static_cast<std::size_t>(tile_total));
    auto progress = job.begin_progress_step(static_cast<std::uint64_t>(static_cast<std::int64_t>(tile_count_z) * tile_count_x));
    auto const border_tiles = border_width / tile_size;
    for (std::int32_t column = 0; column < tile_count_x; ++column) {
        for (std::int32_t row = 0; row < tile_count_z; ++row) {
            progress.set(1, nullptr);
            auto const border = column < border_tiles || column >= tile_count_x - border_tiles || row < border_tiles ||
                                row >= tile_count_z - border_tiles;
            auto const origin = TerrainGridIndex{.x = column * tile_size, .z = row * tile_size};
            tiles[static_cast<std::size_t>(static_cast<std::int64_t>(column) * tile_count_z + row)].reset(
                new TerrainTile(*this, origin, detail_level_count, border ? 1 : 0));
        }
    }
}

void Terrain::create_water_shaders(engine::JobState& job) {
    {
        auto const material = engine::Material::create();
        auto const program = engine::make_shader_program();
        program->options |= first_water_program_options;
        program->render_path = engine::RenderPath::forward;
        program->set_color_from_vertex();
        program->set_alpha_from_vertex();
        material->set_shader_program(program);
        program->shader_core = "result = color;";
        second_pass_water_shader = create_water_shader(job, material.get(), second_pass_shader_flags);
    }
    {
        auto const material = engine::Material::create();
        engine::ShaderSource source;
        source.text.assign("nl3drenderprogram.1.0\n");
        source.text.append("{\n");
        source.text.append("  float3 array0 = pos;\n");
        source.text.append("  startPass(\"depthTexturePass\", attrib0=array0)\n");
        source.text.append("  {\n");
        source.text.append("    depthFunc(LESS);\n");
        engine::append_shader_program_binding(source.text, "    ", "base:data/shaders/water/water_underwater_closing_depthtex.nlvp", "base:data/shaders/water/water_underwater_closing_depthtex.nlfp");
        source.text.append("  }\n");
        source.text.append("}\n");
        material->set_shader_source_moved(source);
        first_pass_water_shader = create_water_shader(job, material.get(), engine::ShaderFlag::screen_space);
    }
    {
        auto const material = engine::Material::create();
        auto const program = engine::make_shader_program();
        program->options |= cutout_water_program_options;
        program->set_color_from_vertex();
        program->set_alpha_from_vertex();
        program->set_depth_function_always();
        program->render_path = engine::RenderPath::post_fx;
        material->set_shader_program(program);
        program->shader_core = "result = color;";
        water_cutout_shader = create_water_shader(job, material.get(), engine::ShaderFlag::screen_space);
    }
}

void Terrain::build_tile_vertex_order() {
    auto const side = tile_vertex_count;
    auto const count = side * side;
    auto const slots = std::max<std::uint32_t>(static_cast<std::uint32_t>(count), 1);
    tile_vertex_indices.assign(slots, -1);
    tile_vertex_grid_indices.assign(slots, -1);
    auto& order = tile_vertex_indices;
    auto& inverse = tile_vertex_grid_indices;
    auto const stride = static_cast<std::int64_t>(side);
    order[0] = 0;
    order[side - 1] = 1;
    auto const last_row = stride * (side - 1);
    order[last_row] = 2;
    order[last_row + side - 1] = 3;
    std::int32_t next = 4;
    for (std::int64_t row = 0; row < side; ++row) {
        if ((row & 1) != 0) {
            continue;
        }
        for (std::int64_t column = 0; column < side; ++column) {
            if ((column & 1) != 0) {
                continue;
            }
            if (order[row * stride + column] == -1) {
                order[row * stride + column] = next++;
            }
        }
    }
    for (std::int64_t row = 0; row < side; ++row) {
        for (std::int64_t column = 0; column < side; ++column) {
            if (order[row * stride + column] == -1) {
                order[row * stride + column] = next++;
            }
        }
    }
    if (side != 0) {
        for (std::uint32_t slot = 0; slot != slots; ++slot) {
            inverse[order[slot]] = static_cast<std::int32_t>(slot);
        }
    }
}

Terrain::Terrain(engine::JobState& job) : Terrain(job, 0x300, 0x80, 1536.0f) {}

Terrain::Terrain(engine::JobState& job, std::int32_t quads, std::int32_t border_width, float extent) {
    TerrainIndexList indices;
    auto progress = job.begin_progress_step(100);
    progress.set(10, "Init Terrain");
    state_flags = {};
    auto* const renderer = engine::Renderer::instance();
    engine::RendererContextAcquisition const acquisition(renderer);
    if (renderer->get_boolean(engine::RendererBoolean::vertex_buffer_pooling_disabled)) {
        state_flags |= TerrainState::pooling_disabled;
    }
    dirty_rect = {};
    tile_size = std::min(quads, MAXIMUM_TILE_SIZE);
    quads_per_dimension = quads;
    tile_count_x = quads / tile_size;
    tile_count_z = quads / tile_size;
    auto const extent_double = static_cast<double>(extent);
    extent_x = extent_double;
    extent_z = extent_double;
    auto const half_extent = extent_double * 0.5;
    half_size_x = half_extent;
    half_size_z = half_extent;
    ASSERT(std::has_single_bit(static_cast<std::uint32_t>(tile_size)));
    tile_mask = tile_size - 1;
    tile_vertex_count = tile_size + 1;
    tile_shift = static_cast<std::uint32_t>(std::countr_zero(static_cast<std::uint32_t>(tile_size)));
    inverse_tile_size = 1.0 / static_cast<double>(tile_size);
    water_light_direction = {.x = 0.0f, .y = 1.0f, .z = 0.0f, .w = -0.0f};
    water_tint = {};
    water_color = {};
    build_tile_vertex_order();
    initialize_vertex_tables();
    auto const full_cells = tile_size * tile_size;
    full_resolution_diagonal_flips.assign(static_cast<std::size_t>(full_cells), 0);
    auto const half_tile = tile_size / 2;
    half_resolution_diagonal_flips.assign(static_cast<std::size_t>(half_tile * half_tile), 0);
    selection_rect = {};
    vertex_count_x = tile_count_x * tile_size + 1;
    vertex_count_z = tile_count_z * tile_size + 1;
    vertex_count = vertex_count_z * vertex_count_x;
    initialize_vertices();
    ASSERT(vertex_count_x == vertex_count_z);
    auto const spacing_divisor = static_cast<double>(vertex_count_z - 1);
    vertex_spacing = extent_double / spacing_divisor;
    inverse_vertex_spacing = spacing_divisor / extent_double;
    std::int32_t levels = 0;
    for (auto remaining = static_cast<std::uint32_t>(tile_size); remaining != 0; remaining >>= 1) {
        ++levels;
    }
    detail_level_count = levels;
    mesh_level_count = 0;
    view_job.reset(new TerrainViewJob(*this));
    progress.set(8, "Creating Indices");
    full_mesh_slices.assign(static_cast<std::size_t>(detail_level_count * 160), {});
    half_mesh_slices.assign(static_cast<std::size_t>((detail_level_count - 1) * 192), {});
    mesh_indices = renderer->create_index_buffer(false);
    mesh_indices->lock();
    {
        auto index_progress = job.begin_progress_step(static_cast<std::uint64_t>(static_cast<std::int64_t>(detail_level_count) << 4));
        build_slice_table(indices, full_mesh_slices, detail_level_count, 0, 10, tile_vertex_count * tile_vertex_count,
                          detail_level_count * EDGE_MASK_COUNT, &index_progress);
    }
    if (detail_level_count > 1) {
        auto const half_side = (((tile_vertex_count - 1) < 0 ? tile_vertex_count : tile_vertex_count - 1) >> 1) + 1;
        build_slice_table(indices, half_mesh_slices, detail_level_count - 1, 1, 12, half_side * half_side,
                          detail_level_count * EDGE_MASK_COUNT - EDGE_MASK_COUNT, nullptr);
    }
    progress.set(2, "Creating Mesh");
    build_collision_faces(indices, 0, level_zero_face_list);
    build_collision_faces(indices, 1, level_one_face_list);
    mesh_indices->unlock();
    build_diagonal_flip_tables();
    build_tile_vertex_hierarchy();
    for (auto& layer : texture_layers) {
        layer.reset_to_defaults();
    }
    texture_layers[0].name.assign("Grass");
    engine::FilePath cloud_texture("intern:data/textures/terrain/DiffuseCloudGreen.jpg");
    texture_layers[0].textures[0].assign_moved(cloud_texture);
    engine::FilePath vegetation_texture("intern:data/textures/terrain/GrassVegetation.jpg");
    texture_layers[0].textures[1].assign_moved(vegetation_texture);
    texture_layers[0].texture_repeats[0] = 0.004f;
    texture_layers[0].texture_repeats[1] = 0.3f;
    layer_count = 1;
    progress.set(0x4f, "Computing Tiles");
    create_tiles(job, border_width);
    progress.set(1, "Creating Material");
    create_water_shaders(job);
}

void Terrain::reset_mesh_resources() {
    mesh_layouts[0].reset();
    mesh_layouts[1].reset();
    water_shaders[0].reset();
    water_shaders[1].reset();
    water_vertex_buffers[0].reset();
    water_vertex_buffers[1].reset();
    scene_object.reset();
    mesh_index_slices = {};
    mesh_level_count = 0;
    water_index_buffer.reset();
}

Terrain::~Terrain() {
    if (has_flag(state_flags, TerrainState::view_job_pending)) {
        view_job->wait_until_finished();
        state_flags &= ~TerrainState::view_job_pending;
    }
    view_job.reset();
    remove_tiles_from_octree();
    for (auto& tile : tiles) {
        ASSERT(tile != nullptr);
        tile->release_resources();
        tile.reset();
    }
    reset_mesh_resources();
    shader_entries.clear();
    full_resolution_buffers.clear();
    half_resolution_buffers.clear();
    mesh_indices.reset();
    water_cutout_shader.reset();
    first_pass_water_shader.reset();
    second_pass_water_shader.reset();
    map_entries.clear();
}

namespace {
constexpr float SLOPE_LIMIT = 0.66f;

constexpr auto SLOPE_STEP = 0.6599f;

constexpr std::uint32_t layer_task_flag = 0x4000;

constexpr std::uint32_t water_task_flag = 0x8000;

float clamped_to_raised_minimum(TerrainDetailLevel const* levels, std::int64_t index, float value) {
    return value < 1.0f && levels[index].raised_minimum ? 1.0f : value;
}
}

std::vector<TerrainDetailLevel> Terrain::begin_compute_detail_levels(engine::ViewState const& view) const {
    std::vector<TerrainDetailLevel> levels;
    if (!has_flag(state_flags, TerrainState::computed) || tile_count_x == 0 || tile_count_z == 0) {
        return levels;
    }
    auto const level_count = detail_level_count;
    levels.resize(tiles.size());
    ComputeDetailLevelsTask const task = {.terrain = this, .levels = levels.data(), .view = &view, .maximum_level = static_cast<float>(level_count - 1)};
    engine::ParallelOptions const options = {.thread_count = engine::engine_thread_count, .priority = engine::parallel_priority()};
    options.parallel_for(0, static_cast<std::int32_t>(levels.size()), [task](std::int32_t begin, std::int32_t end) { task.compute(begin, end); });
    return levels;
}

void Terrain::apply_detail_levels(std::vector<TerrainDetailLevel>& level_buffer) const {
    if (level_buffer.empty()) {
        return;
    }
    auto* const levels = level_buffer.data();
    ASSERT(tile_count_x != 0 && tile_count_z != 0);
    auto const count_x = static_cast<std::int64_t>(tile_count_x);
    auto const count_z = static_cast<std::int64_t>(tile_count_z);
    auto const clamp = [&](std::int64_t index, float value) { return clamped_to_raised_minimum(levels, index, value); };
    bool changed = false;
    do {
        changed = false;
        for (std::int64_t x = 0; x < count_x; ++x) {
            if (count_z < 2) {
                continue;
            }
            auto const base = x * count_z;
            bool pass_changed = false;
            auto previous = base;
            for (std::int64_t z = 1; z < count_z; ++z) {
                auto const current = base + z;
                auto const previous_level = levels[previous].level;
                auto const current_level = levels[current].level;
                auto new_previous = previous_level;
                auto new_current = current_level;
                if (previous_level > current_level + SLOPE_LIMIT) {
                    new_previous = current_level + SLOPE_STEP;
                } else if (current_level > previous_level + SLOPE_LIMIT) {
                    new_current = previous_level + SLOPE_STEP;
                }
                new_previous = clamp(previous, new_previous);
                new_current = clamp(current, new_current);
                if (!(new_previous == previous_level)) {
                    levels[previous].level = new_previous;
                    pass_changed = true;
                }
                if (!(new_current == current_level)) {
                    levels[current].level = new_current;
                    pass_changed = true;
                }
                previous = current;
            }
            if (!pass_changed) {
                continue;
            }
            for (auto z = count_z - 2; z >= 0; --z) {
                auto const lower = base + z;
                auto const upper = lower + 1;
                auto lower_level = levels[lower].level;
                auto upper_level = levels[upper].level;
                if (upper_level > lower_level + SLOPE_LIMIT) {
                    upper_level = lower_level + SLOPE_STEP;
                } else if (lower_level > upper_level + SLOPE_LIMIT) {
                    lower_level = upper_level + SLOPE_STEP;
                }
                levels[upper].level = clamp(upper, upper_level);
                levels[lower].level = clamp(lower, lower_level);
            }
            changed = true;
        }
        for (std::int64_t z = 0; z < count_z; ++z) {
            if (count_x < 2) {
                continue;
            }
            bool pass_changed = false;
            for (std::int64_t x = 0; x < count_x - 1; ++x) {
                auto const previous = x * count_z + z;
                auto const current = previous + count_z;
                auto const previous_level = levels[previous].level;
                auto const current_level = levels[current].level;
                if (previous_level > current_level + SLOPE_LIMIT) {
                    auto const lowered = clamp(previous, current_level + SLOPE_STEP);
                    if (!(lowered == previous_level)) {
                        levels[previous].level = lowered;
                        pass_changed = true;
                    }
                } else if (current_level > previous_level + SLOPE_LIMIT) {
                    auto const lowered = clamp(current, previous_level + SLOPE_STEP);
                    if (!(lowered == current_level)) {
                        levels[current].level = lowered;
                        pass_changed = true;
                    }
                }
            }
            if (!pass_changed) {
                continue;
            }
            for (auto x = count_x - 2; x >= 0; --x) {
                auto const previous = x * count_z + z;
                auto const current = previous + count_z;
                auto const previous_level = levels[previous].level;
                auto const current_level = levels[current].level;
                if (current_level > previous_level + SLOPE_LIMIT) {
                    levels[current].level = clamp(current, previous_level + SLOPE_STEP);
                } else if (previous_level > current_level + SLOPE_LIMIT) {
                    levels[previous].level = clamp(previous, current_level + SLOPE_STEP);
                }
            }
            changed = true;
        }
    } while (changed);
    for (std::int64_t x = 0; x < count_x; ++x) {
        for (std::int64_t z = 0; z < count_z; ++z) {
            auto const index = x * count_z + z;
            auto& tile = *tiles[index];
            auto const own = levels[index].level;
            tile.detail_levels_applied = true;
            tile.detail_levels = {own,
                                  x > 0 ? levels[index - count_z].level : own,
                                  x + 1 < count_x ? levels[index + count_z].level : own,
                                  z + 1 < count_z ? levels[index + 1].level : own,
                                  z > 0 ? levels[index - 1].level : own};
        }
    }
}

std::int32_t Terrain::rounded_cell(float position, float spacing) {
    auto const scaled = position / spacing;
    return static_cast<std::int32_t>(scaled + (scaled >= 0.0f ? 0.5f : -0.49999988f));
}

std::int32_t Terrain::positive_remainder(std::int32_t value, std::int32_t divisor) {
    auto const remainder = value % divisor;
    return remainder < 0 ? remainder + divisor : remainder;
}

namespace {
void remove_scatter_object(TerrainScatterSlot const& slot, TerrainScatterCell const& cell) {
    auto* const object = cell.instance->game_object.get();
    if (object->query_octree() != nullptr) {
        slot.octree->remove(object);
    }
}
}

void Terrain::place_scatter_object(TerrainScatterSlot const& slot, TerrainScatterCell const& cell, std::int32_t x, std::int32_t z,
                                     engine::Vector3<float>& position, engine::JobState& job) const {
    auto const& scene_object_data = slot.scene_object->data;
    auto const flags = scene_object_data.flags;
    auto const location_noise = engine::integer_noise(engine::wrapped_sum(x, z));
    engine::Vector3<float> rotation = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    if ((flags & scene_object_flags::RANDOM_ROTATION_X) != 0) {
        rotation.x = location_noise * slot.rotation_spread.x;
    }
    if ((flags & scene_object_flags::RANDOM_ROTATION_Y) != 0) {
        rotation.y = engine::integer_noise(engine::wrapped_sum(engine::wrapped_product(x, 47), z)) * slot.rotation_spread.y;
    }
    if ((flags & scene_object_flags::RANDOM_ROTATION_Z) != 0) {
        rotation.z = location_noise * slot.rotation_spread.z;
    }
    auto const clamped_x = clamped_to_half_size(position.x, half_size_x);
    auto const clamped_z = clamped_to_half_size(position.z, half_size_z);
    std::array<engine::Vector3<float>, 3> corners;
    std::array<TerrainGridIndex, 3> indices;
    triangle_at(clamped_x, clamped_z, corners, indices);
    engine::Plane<float> plane;
    plane.set_from_points(corners[0], corners[1], corners[2], true);
    position.y = (-plane.normal.x * clamped_x - plane.offset - plane.normal.z * clamped_z) / plane.normal.y;
    if ((flags & scene_object_flags::ADJUST_TERRAIN_SLOPE) != 0) {
        engine::Matrix4x3rm<float> matrix;
        matrix.set_rotation_around_y(-rotation.y);
        auto const rotated = matrix.rotate_vector(plane.normal);
        rotation.x = std::atan2(rotated.z, rotated.y);
        rotation.z = std::atan2(-rotated.x, rotated.y);
    }
    auto const scale_noise_seed = engine::wrapped_difference(x, z);
    engine::Vector3<float> scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    if ((flags & scene_object_flags::RANDOM_SCALE_X) != 0) {
        scale.x = random_scale_factor(engine::integer_noise(scale_noise_seed), scene_object_data.random_scale_variation.x);
    }
    if ((flags & scene_object_flags::RANDOM_SCALE_Y) != 0) {
        scale.y = random_scale_factor(engine::integer_noise(scale_noise_seed), scene_object_data.random_scale_variation.y);
    }
    if ((flags & scene_object_flags::RANDOM_SCALE_Z) != 0) {
        scale.z = random_scale_factor(engine::integer_noise(scale_noise_seed), scene_object_data.random_scale_variation.z);
    }
    cell.instance->set_transform(&job, &position, &scale, &rotation);
    auto* const object = cell.instance->game_object.get();
    object->reset_extra_data_states(true);
    if (object->query_octree() == nullptr) {
        slot.octree->insert(object);
    }
}

double Terrain::random_normal(double mean, double deviation, std::mt19937& random) {
    auto const signed_fraction = [&random] {
        return std::clamp(static_cast<double>(random()) / static_cast<double>(std::mt19937::max()) * 2.0 + -1.0, -1.0, 1.0);
    };
    auto remaining_attempts = 1000;
    while (true) {
        auto const first = signed_fraction();
        auto const second = signed_fraction();
        --remaining_attempts;
        if (remaining_attempts == 0) {
            return first * deviation + mean;
        }
        auto const squared_radius = first * first + second * second;
        if (squared_radius < 1.0 && !(squared_radius < 0.001)) {
            auto const factor = std::sqrt(std::log(squared_radius) * -2.0 / squared_radius);
            return first * factor * deviation + mean;
        }
    }
}

bool Terrain::layer_density_admits(std::size_t layer, std::array<TerrainGridIndex, 3> const& indices, std::int32_t x, std::int32_t z) const {
    auto const shift = static_cast<std::uint32_t>(layer) * 4;
    std::uint32_t weight_sum = 0;
    for (auto const& index : indices) {
        weight_sum += (vertices[vertex_count_z * index.x + index.z].layer_weights >> shift) & 0xf;
    }
    auto const intensity = static_cast<float>(weight_sum) / 45.0f;
    if (intensity == 1.0f) {
        return true;
    }
    if (intensity == 0.0f) {
        return false;
    }
    auto const seed = engine::wrapped_sum(engine::wrapped_sum(engine::wrapped_product(x, 3), engine::wrapped_product(static_cast<std::int32_t>(layer), 49)), z);
    auto const threshold = std::clamp(static_cast<double>(engine::integer_noise(seed) * 0.5f) + 0.5, 0.0, 1.0);
    return intensity >= static_cast<float>(threshold);
}

void Terrain::update_scatter_cell(std::size_t layer, TerrainScatterSlot const& slot, TerrainScatterCell const& cell, std::int32_t x, std::int32_t z,
                                    engine::JobState& job) const {
    auto const spacing = slot.scene_object->data.autoplant_spacing_distance;
    auto const spread = spacing * slot.scene_object->data.autoplant_spacing_jitter;
    auto const first_noise = engine::integer_noise(engine::wrapped_sum(x, engine::wrapped_product(z, 38)));
    auto const second_noise = engine::integer_noise(engine::wrapped_difference(engine::wrapped_product(x, 13), engine::wrapped_product(z, 7)));
    engine::Vector3<float> position = {.x = static_cast<float>(x) * spacing + spread * first_noise,
                                     .y = 0.0f,
                                     .z = static_cast<float>(z) * spacing + spread * second_noise};
    if (!(half_size_x >= static_cast<double>(std::fabs(position.x))) ||
        !(half_size_z >= static_cast<double>(std::fabs(position.z))) || !is_area_unoccupied(position.x, position.z, spacing * 0.6f)) {
        remove_scatter_object(slot, cell);
        return;
    }
    std::array<engine::Vector3<float>, 3> corners;
    std::array<TerrainGridIndex, 3> indices;
    triangle_at(clamped_to_half_size(position.x, half_size_x), clamped_to_half_size(position.z, half_size_z), corners, indices);
    if (!layer_density_admits(layer, indices, x, z)) {
        remove_scatter_object(slot, cell);
        return;
    }
    place_scatter_object(slot, cell, x, z, position, job);
}

void Terrain::update_scatter_slot(std::size_t layer, TerrainScatterSlot& slot, engine::ViewState const& view, engine::JobState& job) const {
    if (slot.octree == nullptr) {
        return;
    }
    auto const ring = slot.ring_size;
    auto const spacing = slot.scene_object->data.autoplant_spacing_distance;
    auto const half_ring = ring / 2;
    auto const origin_x = rounded_cell(view.level_of_detail_position.x, spacing) - half_ring;
    auto const origin_z = rounded_cell(view.level_of_detail_position.z, spacing) - half_ring;
    if (origin_x == slot.origin_x && origin_z == slot.origin_z) {
        return;
    }
    slot.origin_x = origin_x;
    slot.origin_z = origin_z;
    if (ring < 1) {
        return;
    }
    auto const origin_x_remainder = positive_remainder(origin_x, ring);
    auto const origin_z_remainder = positive_remainder(origin_z, ring);
    for (std::int32_t row_offset = 0; row_offset != ring; ++row_offset) {
        auto const x = origin_x + row_offset;
        auto const row_sum = origin_x_remainder + row_offset;
        auto const row = row_sum - (row_sum < ring ? 0 : ring);
        for (std::int32_t column_offset = 0; column_offset != ring; ++column_offset) {
            auto const z = origin_z + column_offset;
            auto const column_sum = origin_z_remainder + column_offset;
            auto const column = column_sum - (column_sum < ring ? 0 : ring);
            auto const cell_index = static_cast<std::size_t>(row * ring + column);
            ASSERT_VECTOR_INDEX(cell_index, slot.cells.size());
            auto& cell = slot.cells[cell_index];
            if (cell.x == x && cell.z == z) {
                continue;
            }
            cell.x = x;
            cell.z = z;
            update_scatter_cell(layer, slot, cell, x, z, job);
        }
    }
}

void Terrain::setup_layer_render(engine::ViewState const& view) {
    if ((view.render_layer_mask & layer_task_flag) == 0) {
        return;
    }
    engine::JobState job;
    for (std::size_t layer = 0; layer != scatter_slots.size(); ++layer) {
        for (auto& slot : scatter_slots[layer]) {
            update_scatter_slot(layer, slot, view, job);
        }
    }
    if (has_flag(state_flags, TerrainState::view_job_pending)) {
        view_job->wait_until_finished();
        state_flags &= ~TerrainState::view_job_pending;
    }
    auto* const pending_job = view_job.get();
    pending_job->view.assign(view);
    pending_job->enqueue(engine::BackgroundJobPriority::urgent);
    state_flags |= TerrainState::view_job_pending;
}

void Terrain::render_plants(engine::ViewState const& view) {
    if (has_flag(state_flags, TerrainState::view_job_pending)) {
        view_job->wait_until_finished();
        state_flags &= ~TerrainState::view_job_pending;
    }
    auto const& batches = view_job->plant_batches;
    for (auto const& batch : batches) {
        const_cast<engine::GameObject*>(batch.object)->render(&view, batch.level_of_detail);
    }
}

bool Terrain::setup_render(engine::ViewState const& view) {
    water_visible = false;
    auto detail_levels = begin_compute_detail_levels(view);
    auto const mask = view.render_layer_mask;
    auto const layer_task_enabled = (mask & layer_task_flag) != 0;
    auto const water_task_enabled = (mask & water_task_flag) != 0;
    auto const water_task_index = 1 + (layer_task_enabled ? 1 : 0);
    auto const layer_task = layer_task_enabled ? 1 : -1;
    auto const water_task = water_task_enabled ? water_task_index : -1;
    auto const task_count = water_task_index + (water_task_enabled ? 1 : 0);
    engine::ParallelOptions const options = {.thread_count = engine::engine_thread_count, .priority = engine::parallel_priority()};
    options.parallel_for_each(0, task_count, [&](std::int32_t task) {
        if (task == 0) {
            apply_detail_levels(detail_levels);
            detail_levels = {};
            return;
        }
        if (task == layer_task) {
            setup_layer_render(view);
            return;
        }
        if (task == water_task) {
            update_water_visibility(view);
        }
    });
    return water_visible;
}

namespace {
constexpr std::uint32_t MINIMUM_SLICE_INDEX_COUNT = 3;

constexpr std::int32_t LEVEL_STEP = 5;
}

bool Terrain::slice_has_triangle(engine::IndexSlice const& slice, std::int32_t first_vertex, std::int32_t second_vertex) const {
    auto const* const indices = mesh_indices->indices.data();
    auto const triangle_count = static_cast<std::uint64_t>(slice.count) / 3;
    auto position = static_cast<std::int32_t>(slice.first);
    for (std::uint64_t triangle = 0; triangle != triangle_count; ++triangle, position += 3) {
        auto const* const corners = indices + position;
        auto const contains = [&](std::int32_t vertex) {
            auto const value = static_cast<std::uint32_t>(vertex);
            return value == corners[0] || value == corners[1] || value == corners[2];
        };
        if (contains(first_vertex) && contains(second_vertex)) {
            return true;
        }
    }
    return false;
}

void Terrain::build_flip_table(std::vector<std::uint8_t>& flips, std::int32_t cells, std::int32_t entry, std::int32_t vertex_step) const {
    auto const side = static_cast<std::int64_t>(tile_vertex_count);
    auto const& order = tile_vertex_indices;
    auto const slice = full_mesh_slices[entry];
    if (slice.count <= 2) {
        std::fill_n(flips.begin(), static_cast<std::size_t>(cells) * static_cast<std::size_t>(cells), 0);
        return;
    }
    for (std::int64_t outer = 0; outer < cells; ++outer) {
        for (std::int64_t inner = 0; inner < cells; ++inner) {
            auto const first_vertex = order[outer * vertex_step + inner * vertex_step * side];
            auto const second_vertex = order[outer * vertex_step + vertex_step + (inner + 1) * vertex_step * side];
            flips[outer * cells + inner] = slice_has_triangle(slice, first_vertex, second_vertex) ? 1 : 0;
        }
    }
}

void Terrain::build_diagonal_flip_tables() {
    auto const cells = tile_size;
    if (cells < 1) {
        return;
    }
    build_flip_table(full_resolution_diagonal_flips, cells, 0, 1);
    if (cells < 2) {
        return;
    }
    auto const half_cells = cells / 2;
    build_flip_table(half_resolution_diagonal_flips, half_cells, EDGE_MASK_COUNT, 2);
}

void Terrain::build_tile_vertex_hierarchy() {
    auto const side = tile_vertex_count;
    for (std::int32_t row = 0; row < side; ++row) {
        for (std::int32_t column = 0; column < side; ++column) {
            auto const vertex = static_cast<std::int64_t>(tile_vertex_indices[row * side + column]);
            auto const corner_level = detail_level_count * LEVEL_STEP - LEVEL_STEP;
            auto const is_corner = (row == 0 || row == tile_size) && (column == 0 || column == tile_size);
            if (is_corner) {
                tile_vertex_levels[vertex] = corner_level;
                tile_vertex_parents[vertex] = {.first = static_cast<std::int32_t>(vertex), .second = static_cast<std::int32_t>(vertex)};
                continue;
            }
            auto const combined = row | column;
            std::int32_t base = -1;
            for (std::int32_t level = detail_level_count - 2; level >= 0; --level) {
                if ((combined & ~(-1 << level)) == 0) {
                    base = level * LEVEL_STEP;
                    break;
                }
            }
            std::int32_t level_value = base + 4;
            if (row == 0) {
                level_value = base + 1;
            } else if (row == tile_size) {
                level_value = base + 2;
            } else if (column == tile_size) {
                level_value = base + 3;
            } else if (column != 0) {
                level_value = base;
            }
            tile_vertex_levels[vertex] = level_value;
            std::int32_t found_level = 0;
            for (std::int32_t level = 0; level < detail_level_count; ++level) {
                if ((combined & ~(-1 << level)) == 0) {
                    found_level = level + 1;
                }
            }
            auto const step = 1 << (found_level - 1);
            auto const column_valid = column - step >= 0 && column + step < side;
            auto const row_valid = row - step >= 0 && row + step < side;
            auto const entry = found_level * EDGE_MASK_COUNT;
            auto const slice = full_mesh_slices[entry];
            auto const order_at = [&](std::int32_t at_row, std::int32_t at_column) { return tile_vertex_indices[at_row * side + at_column]; };
            auto const store = [&](std::int32_t first, std::int32_t second) { tile_vertex_parents[vertex] = {.first = first, .second = second}; };
            if (column_valid && slice.count >= MINIMUM_SLICE_INDEX_COUNT) {
                auto const first = order_at(row, column + step);
                auto const second = order_at(row, column - step);
                if (slice_has_triangle(slice, first, second)) {
                    store(first, second);
                    continue;
                }
            }
            if (row_valid && slice.count >= MINIMUM_SLICE_INDEX_COUNT) {
                auto const first = order_at(row - step, column);
                auto const second = order_at(row + step, column);
                if (slice_has_triangle(slice, first, second)) {
                    store(first, second);
                    continue;
                }
            }
            if (column_valid && row_valid && slice.count >= MINIMUM_SLICE_INDEX_COUNT) {
                auto const first = order_at(row - step, column + step);
                auto const second = order_at(row + step, column - step);
                if (slice_has_triangle(slice, first, second)) {
                    store(first, second);
                    continue;
                }
                auto const third = order_at(row - step, column - step);
                auto const fourth = order_at(row + step, column + step);
                if (slice_has_triangle(slice, third, fourth)) {
                    store(third, fourth);
                    continue;
                }
            }
            ASSERT(false);
        }
    }
}

namespace {
constexpr std::uint32_t MAXIMUM_TERRAIN_LAYERS = 8;

constexpr std::uint8_t vertex_selected_flag = 0x1;
}

void Terrain::finish(std::int32_t layer_count) {
    if (static_cast<std::uint32_t>(layer_count) - 1u >= MAXIMUM_TERRAIN_LAYERS) {
        return;
    }
    this->layer_count = layer_count;
}

void Terrain::set_layer(std::int32_t index, TerrainLayerValues const& layer) {
    ASSERT(static_cast<std::uint32_t>(index) < MAXIMUM_TERRAIN_LAYERS);
    texture_layers[static_cast<std::uint32_t>(index)].assign(layer);
}

std::int32_t Terrain::first_selected_vertex() const {
    for (std::int32_t index = 0; index < vertex_count; ++index) {
        if ((vertices[index].flags & vertex_selected_flag) != 0) {
            return index;
        }
    }
    return -1;
}

namespace {
constexpr std::size_t SOUND_PATH_COUNT = 4;

constexpr std::size_t MAXIMUM_SOUND_SLOTS = 8;

constexpr std::int32_t LARGEST_MAP_SIZE = 0x400;

constexpr engine::TextureFlag map_texture_flags = engine::clamped_texture_flags;

constexpr float MINIMUM_NORMAL_LENGTH = 0x1p-22f;

constexpr float NORMAL_HEIGHT_BASE = 4.0f;

constexpr float UNDERWATER_DEPTH_SCALE = 8.0f;

struct ContextLock {
    bool locked = false;
    engine::RendererContext* context;

    ContextLock() : context(engine::RendererContext::acquire(engine::Renderer::instance(), &locked)) {}
    ContextLock(ContextLock const&) = delete;
    ContextLock& operator=(ContextLock const&) = delete;

    ~ContextLock() {
        context->release(locked);
    }
};

struct AxisPartition {
    std::vector<std::int32_t> widths;
    std::vector<std::int32_t> tile_counts;
    std::vector<std::int32_t> offsets;
};

AxisPartition partition_axis(std::int32_t tile_count, std::int32_t tile_size, std::int32_t tile_vertex_count, std::int32_t maximum_size) {
    AxisPartition partition;
    auto remaining = tile_count;
    while (remaining > 0) {
        std::int32_t count = 0;
        auto extent = tile_vertex_count + 2;
        do {
            ++count;
            extent += tile_size;
        } while (extent <= maximum_size && remaining > count);
        partition.widths.push_back(extent - tile_size);
        partition.tile_counts.push_back(count);
        partition.offsets.push_back((tile_vertex_count - 1) * (tile_count - remaining) + -1);
        remaining -= count;
    }
    return partition;
}
}

std::int32_t Terrain::power_of_two_extent(std::int32_t width) {
    if (width == 0) {
        return 0;
    }
    if (width < 0) {
        return width;
    }
    std::uint32_t power = 1;
    std::uint32_t candidate;
    do {
        candidate = power;
        power <<= 1;
    } while (candidate < static_cast<std::uint32_t>(width));
    return static_cast<std::int32_t>(candidate);
}

void Terrain::place_tiles_on_map(std::int32_t chunk_index, std::int32_t texture_width, std::int32_t texture_height, std::int32_t tile_x_base,
                                   std::int32_t tile_z_base, std::int32_t x_tile_count, std::int32_t z_tile_count) {
    constexpr float HALF_TEXEL = 0.5f;
    constexpr float BORDER = 1.0f;
    constexpr float TWO_BORDERS = -2.0f;
    auto const tile_size = this->tile_size;
    auto const width_float = static_cast<float>(texture_width);
    auto const height_float = static_cast<float>(texture_height);
    for (std::int32_t tile_z = 0; tile_z < z_tile_count; ++tile_z) {
        for (std::int32_t tile_x = 0; tile_x < x_tile_count; ++tile_x) {
            auto* const tile = tiles[(tile_x_base + tile_x) * tile_count_z + (tile_z_base + tile_z)].get();
            tile->map_index = chunk_index;
            auto const extent = static_cast<float>(tile_size + 2);
            float offset_x = 0;
            float scale_x = 0;
            if (texture_width >= 1) {
                offset_x = static_cast<float>(tile_size * tile_x);
                offset_x = offset_x + HALF_TEXEL;
                offset_x = offset_x + BORDER;
                offset_x = offset_x / width_float;
                scale_x = extent + TWO_BORDERS;
                scale_x = scale_x / width_float;
            }
            tile->map_offset_x = offset_x;
            tile->map_scale_x = scale_x;
            float offset_z = 0;
            float scale_z = 0;
            if (texture_height >= 1) {
                offset_z = static_cast<float>(tile_size * tile_z);
                offset_z = offset_z + HALF_TEXEL;
                offset_z = offset_z + BORDER;
                offset_z = offset_z / height_float;
                scale_z = extent + TWO_BORDERS;
                scale_z = scale_z / height_float;
            }
            tile->map_offset_z = offset_z;
            tile->map_scale_z = scale_z;
            auto const& owner = *tile->terrain;
            auto const divisor = static_cast<double>(static_cast<float>(owner.tile_vertex_count - 1));
            auto const negated_scale_z = -scale_z;
            tile->map_world_scale = {
                .x = static_cast<float>((static_cast<double>(scale_x) / owner.vertex_spacing) / divisor),
                .y = static_cast<float>((static_cast<double>(negated_scale_z) / owner.vertex_spacing) / divisor),
            };
            auto const center_x = ((owner.extent_x * 0.5) / owner.vertex_spacing - static_cast<double>(tile->origin_x)) / divisor;
            auto const center_z = ((owner.extent_z * 0.5) / owner.vertex_spacing - static_cast<double>(tile->origin_z)) / divisor;
            tile->map_world_offset = {
                .x = static_cast<float>(static_cast<double>(scale_x) * center_x + static_cast<double>(offset_x)),
                .y = static_cast<float>(static_cast<double>(scale_z) * center_z + static_cast<double>(offset_z)),
            };
        }
    }
}

void Terrain::load_layer_foot_step_sounds() {
    std::array<std::shared_ptr<engine::FootStepSoundSetup>, MAXIMUM_SOUND_SLOTS> loaded;
    for (std::int64_t layer = 0; layer < layer_count; ++layer) {
        auto const* const paths = texture_layers[static_cast<std::size_t>(layer)].listed_paths.data();
        auto const complete = std::all_of(paths, paths + SOUND_PATH_COUNT, [](engine::FilePath const& path) { return !path.text.empty(); });
        if (!complete) {
            continue;
        }
        loaded[static_cast<std::size_t>(layer)] = engine::foot_step_sound_setup(SOUND_PATH_COUNT, paths);
    }
    for (std::size_t index = 0; index < MAXIMUM_SOUND_SLOTS; ++index) {
        foot_step_sound_setups[index].reset();
        if (static_cast<std::int64_t>(index) < layer_count) {
            foot_step_sound_setups[index] = std::move(loaded[index]);
        }
    }
}

void Terrain::create_maps(bool normal_maps) {
    ContextLock const lock;
    auto* const renderer = engine::Renderer::instance();
    map_entries.clear();
    dirty_min_x = -1;
    dirty_max_x = -1;
    dirty_min_z = -1;
    dirty_max_z = -1;
    std::int32_t maximum_size = 0;
    renderer->get_integer(engine::RendererInteger::maximum_texture_size, &maximum_size);
    maximum_size = std::min(maximum_size, LARGEST_MAP_SIZE);
    if (tile_vertex_count + 2 > maximum_size) {
        engine::Tools::intern_error("terrain detail too high");
    }
    auto const format = !normal_maps ? engine::PixelFormat::rgbx8
                                     : (engine::RendererStaticFlags::instance().core_profile_context ? engine::PixelFormat::rg8
                                                                                                     : engine::PixelFormat::luminance8_alpha8);
    auto const fill_map_buffer = [normal_maps](std::uint8_t* buffer, std::int32_t texture_width, std::int32_t texture_height) {
        if (texture_height < 1 || texture_width <= 0) {
            return;
        }
        auto const rows = static_cast<std::uint32_t>(texture_height);
        auto const columns = static_cast<std::uint32_t>(texture_width);
        if (!normal_maps) {
            std::int32_t row_offset = 0;
            for (std::uint32_t row = 0; row != rows; ++row) {
                std::memset(buffer + row_offset, 0xff, static_cast<std::uint64_t>(columns) * 4);
                row_offset += texture_width * 4;
            }
            return;
        }
        auto const flat = engine::normal_color({.x = 0.0f, .y = 1.0f, .z = 0.0f}, true);
        std::int32_t row_offset = 0;
        for (std::uint32_t row = 0; row != rows; ++row) {
            auto offset = row_offset;
            for (std::uint32_t column = columns; column != 0; --column) {
                buffer[offset] = static_cast<std::uint8_t>(flat);
                buffer[offset + 1] = static_cast<std::uint8_t>(flat >> 16);
                offset += 2;
            }
            row_offset += texture_width << 1;
        }
    };
    std::uint8_t const bytes_per_pixel = normal_maps ? 2 : 4;
    auto const partition_x = partition_axis(tile_count_x, tile_size, tile_vertex_count, maximum_size);
    auto const partition_z = partition_axis(tile_count_z, tile_size, tile_vertex_count, maximum_size);
    auto const chunk_count_x = partition_x.tile_counts.size();
    auto const chunk_count_z = partition_z.tile_counts.size();
    auto const total = chunk_count_x * chunk_count_z;
    if (total > map_entries.size()) {
        map_entries.resize(total);
    }
    if (chunk_count_x != 0 && chunk_count_z != 0) {
        std::int32_t tile_x_base = 0;
        std::int64_t chunk_index = 0;
        for (std::size_t column = 0; column != chunk_count_x; ++column) {
            auto const texture_width = power_of_two_extent(partition_x.widths[column]);
            std::int32_t tile_z_base = 0;
            for (std::size_t row = 0; row != chunk_count_z; ++row, ++chunk_index) {
                auto const texture_height = power_of_two_extent(partition_z.widths[row]);
                engine::BitmapSize const size = {.width = texture_width, .height = texture_height};
                auto flags = map_texture_flags;
                auto texture = engine::create_blank_texture(&size, format, &flags);
                auto map = std::make_unique<engine::PartialTexture>(texture, bytes_per_pixel);
                auto const buffer_bytes = texture_width * bytes_per_pixel * texture_height;
                auto* const buffer = buffer_bytes == 0 ? nullptr : static_cast<std::uint8_t*>(engine::allocate_aligned_memory(static_cast<std::size_t>(buffer_bytes)));
                fill_map_buffer(buffer, texture_width, texture_height);
                if (normal_maps) {
                    map->update_from_memory_two_bytes(buffer, texture_width, 0, 0, texture_width, texture_height);
                    map->flush_two_bytes(lock.context);
                } else {
                    map->update_from_memory(reinterpret_cast<std::uint32_t const*>(buffer), texture_width, 0, 0, texture_width, texture_height,
                                            map->swaps_red_and_blue);
                    map->flush(lock.context);
                }
                auto& entry = map_entries[static_cast<std::size_t>(chunk_index)];
                entry.texture = std::move(map);
                auto const first_x = partition_x.offsets[column];
                auto const first_z = partition_z.offsets[row];
                entry.first_x = first_x;
                entry.first_z = first_z;
                entry.last_x = first_x + partition_x.widths[column];
                entry.last_z = first_x + partition_z.widths[row];
                auto const x_tile_count = partition_x.tile_counts[column];
                auto const z_tile_count = partition_z.tile_counts[row];
                if (z_tile_count > 0 && x_tile_count >= 1 && normal_maps) {
                    place_tiles_on_map(static_cast<std::int32_t>(chunk_index), texture_width, texture_height, tile_x_base, tile_z_base,
                                       x_tile_count, z_tile_count);
                }
                if (buffer != nullptr) {
                    engine::free_aligned_memory(buffer);
                }
                tile_z_base += z_tile_count;
            }
            tile_x_base += partition_x.tile_counts[column];
        }
    }
    if (normal_maps) {
        state_flags |= TerrainState::normal_maps_dirty;
    }
    dirty_min_x = 0;
    dirty_min_z = 0;
    dirty_max_x = vertex_count_x;
    dirty_max_z = vertex_count_z;
    update_maps(normal_maps);
}

void Terrain::update_maps(bool normal_maps) {
    ContextLock const lock;
    auto const min_x = dirty_min_x;
    auto const max_x = dirty_max_x;
    auto const min_z = dirty_min_z;
    auto const max_z = dirty_max_z;
    auto const bytes_per_pixel = normal_maps ? 2 : 4;
    auto const reset_bounds = [&] {
        dirty_min_x = -1;
        dirty_max_x = -1;
        dirty_min_z = -1;
        dirty_max_z = -1;
    };
    if (!(max_x > min_x && max_z > min_z) || map_entries.empty()) {
        reset_bounds();
        return;
    }
    auto const* const park = owner_park;
    for (auto* map = map_entries.data(); map != map_entries.data() + map_entries.size(); ++map) {
        auto* const texture = map->texture.get();
        if (texture == nullptr) {
            continue;
        }
        if (dirty_min_x >= map->last_x || dirty_max_x <= map->first_x || dirty_min_z >= map->last_z ||
            dirty_max_z <= map->first_z) {
            continue;
        }
        auto const lower_x = min_x > map->first_x ? min_x - 1 : map->first_x;
        auto const upper_x = map->last_x > max_x ? max_x + 1 : map->last_x;
        auto const lower_z = min_z > map->first_z ? min_z - 1 : map->first_z;
        auto const upper_z = map->last_z > max_z ? max_z + 1 : map->last_z;
        auto const width = upper_x - lower_x;
        auto const height = upper_z - lower_z;
        auto const row_bytes = width * bytes_per_pixel;
        auto const buffer_bytes = row_bytes * height;
        auto* const buffer = buffer_bytes == 0 ? nullptr : static_cast<std::uint8_t*>(engine::allocate_aligned_memory(static_cast<std::size_t>(buffer_bytes)));
        if (upper_z > lower_z && upper_x > lower_x) {
            std::int32_t row_offset = 0;
            for (auto z = lower_z; z != upper_z; ++z) {
                auto const clamped_z = clamped_index(z, vertex_count_z - 1);
                auto* output = buffer + row_offset;
                for (auto x = lower_x; x != upper_x; ++x, output += bytes_per_pixel) {
                    auto const clamped_x = clamped_index(x, vertex_count_x - 1);
                    auto const center = static_cast<std::int64_t>(vertex_count_z * clamped_x + clamped_z);
                    auto const left = clamped_x > 0 ? static_cast<std::int64_t>(vertex_count_z * (clamped_x - 1) + clamped_z) : center;
                    auto const right = clamped_x < vertex_count_x - 1 ? static_cast<std::int64_t>(center + vertex_count_z) : center;
                    auto const lower = clamped_z > 0 ? center - 1 : center;
                    auto const upper = clamped_z < vertex_count_z - 1 ? center + 1 : center;
                    if (normal_maps) {
                        auto const height_right = vertices[right].decoded_height();
                        auto const height_lower = vertices[lower].decoded_height();
                        auto const height_left = vertices[left].decoded_height();
                        auto const height_upper = vertices[upper].decoded_height();
                        auto const difference_x = height_left - height_right;
                        auto const difference_z = height_upper - height_lower;
                        auto const slope_x = static_cast<float>(static_cast<double>(difference_x) * inverse_vertex_spacing);
                        auto const slope_z = static_cast<float>(static_cast<double>(difference_z) * inverse_vertex_spacing);
                        auto length = slope_x * slope_x + NORMAL_HEIGHT_BASE;
                        length = slope_z * slope_z + length;
                        length = std::sqrt(length);
                        engine::Vector3<float> normal;
                        if (!(length < MINIMUM_NORMAL_LENGTH)) {
                            auto const inverse_length = 1.0f / length;
                            normal = {.x = slope_x * inverse_length, .y = inverse_length + inverse_length, .z = slope_z * inverse_length};
                        }
                        auto const color = engine::normal_color(normal, true);
                        output[0] = static_cast<std::uint8_t>(color);
                        output[1] = static_cast<std::uint8_t>(color >> 16);
                        continue;
                    }
                    auto const height_left = vertices[left].decoded_height();
                    auto const height_right = vertices[right].decoded_height();
                    auto const height_lower = vertices[lower].decoded_height();
                    auto const height_upper = vertices[upper].decoded_height();
                    auto const slope_x = static_cast<float>(inverse_vertex_spacing * static_cast<double>(height_left - height_right));
                    auto const slope_z = static_cast<float>(inverse_vertex_spacing * static_cast<double>(height_upper - height_lower));
                    auto length = slope_x * slope_x + NORMAL_HEIGHT_BASE;
                    length = slope_z * slope_z + length;
                    length = std::sqrt(length);
                    float normal_x = 0;
                    float normal_y = 0;
                    float normal_z = 0;
                    if (!(length < MINIMUM_NORMAL_LENGTH)) {
                        auto const inverse_length = 1.0f / length;
                        normal_x = inverse_length * slope_x;
                        normal_y = inverse_length + inverse_length;
                        normal_z = inverse_length * slope_z;
                    }
                    std::uint32_t color = 0xff000000u;
                    if (park != nullptr) {
                        auto const* const light = park->sun_light.get();
                        engine::Vector3<float> lit = light->secondary_color;
                        auto const weighted_y = normal_y * light->direction.y;
                        auto dot = light->direction.x * normal_x + weighted_y;
                        dot = light->direction.z * normal_z + dot;
                        if (dot > 0.0f) {
                            if (dot >= 1.0f) {
                                lit.x = lit.x + light->color.x;
                                lit.y = lit.y + light->color.y;
                                lit.z = lit.z + light->color.z;
                            } else {
                                lit.x = light->color.x * dot + lit.x;
                                lit.y = light->color.y * dot + lit.y;
                                lit.z = light->color.z * dot + lit.z;
                            }
                        }
                        auto const surface_height = vertices[center].decoded_height();
                        if (!(surface_height >= 0.0f)) {
                            auto depth = 0.0f - surface_height;
                            depth = depth + UNDERWATER_DEPTH_SCALE;
                            auto const factor = UNDERWATER_DEPTH_SCALE / depth;
                            lit.x = factor * lit.x;
                            lit.y = lit.y * factor;
                            lit.z = lit.z * factor;
                        }
                        engine::PackedColor packed;
                        packed.channels = color;
                        packed.set_from_linear_rgb(lit);
                        color = packed.channels;
                    }
                    std::memcpy(output, &color, sizeof(color));
                }
                row_offset += row_bytes;
            }
        }
        auto const destination_x = lower_x - map->first_x;
        auto const destination_z = lower_z - map->first_z;
        if (normal_maps) {
            texture->update_from_memory_two_bytes(buffer, width, destination_x, destination_z, width, height);
            texture->flush_two_bytes(lock.context);
        } else {
            texture->update_from_memory(reinterpret_cast<std::uint32_t const*>(buffer), width, destination_x, destination_z, width, height, false);
            texture->flush(lock.context);
        }
        if (buffer != nullptr) {
            engine::free_aligned_memory(buffer);
        }
    }
    reset_bounds();
}

namespace {
constexpr std::uint8_t VERTEX_RESTORED_CLEAR_MASK = 0xe7;

constexpr std::uint8_t vertex_restored_flags = 0x6;
}

std::int32_t Terrain::first_flagged_vertex(std::uint8_t mask) const {
    for (std::int32_t index = 0; index < vertex_count; ++index) {
        if ((vertices[index].flags & mask) != 0) {
            return index;
        }
    }
    return -1;
}

std::int32_t Terrain::next_flagged_vertex(std::int32_t after, std::uint8_t mask) const {
    for (auto index = static_cast<std::int64_t>(after) + 1; index < vertex_count; ++index) {
        if ((vertices[index].flags & mask) != 0) {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}

std::int32_t Terrain::next_manually_painted_vertex(std::int32_t after) const {
    auto const used_layers = static_cast<std::uint32_t>((1u << layer_count) - 1u);
    for (auto index = static_cast<std::int64_t>(std::max(after, -1)) + 1; index < vertex_count; ++index) {
        if ((vertices[index].manual_layer_flags & used_layers) != 0) {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}

void Terrain::restore_previous_vertices(TerrainEditRecord const* record) {
    if (record == nullptr) {
        return;
    }
    for (auto const& entry : record->previous) {
        auto& vertex = vertices[vertex_count_z * entry.index.x + entry.index.z];
        vertex.height = entry.vertex.height;
        vertex.layer_weights = entry.vertex.layer_weights;
        vertex.manual_layer_flags = entry.vertex.manual_layer_flags;
        vertex.flags = static_cast<std::uint8_t>((vertex.flags & VERTEX_RESTORED_CLEAR_MASK) | vertex_restored_flags);
        mark_vertex_dirty(entry.index.x, entry.index.z, true, true);
    }
}

void Terrain::restore_changed_vertices(TerrainEditRecord const* record) {
    if (record == nullptr) {
        return;
    }
    for (auto const& entry : record->changed) {
        auto& vertex = vertices[vertex_count_z * entry.index.x + entry.index.z];
        vertex.height = entry.vertex.height;
        vertex.layer_weights = entry.vertex.layer_weights;
        vertex.manual_layer_flags = entry.vertex.manual_layer_flags;
        vertex.flags = static_cast<std::uint8_t>((vertex.flags & VERTEX_RESTORED_CLEAR_MASK) | vertex_restored_flags);
        mark_vertex_dirty(entry.index.x, entry.index.z, true, true);
    }
}

namespace {
constexpr std::int32_t SCATTER_RING_SIZE = 0x5a;

constexpr std::size_t SCATTER_CELL_COUNT = 0x1fa4;

constexpr std::uint8_t scatter_object_flag = 0x8;

constexpr std::int32_t scatter_load_mode = 2;

constexpr std::uint64_t LAYER_STEP_COUNT = 8;

constexpr std::uint64_t LOAD_STEP_COUNT = 2;

constexpr std::uint64_t INSTANCE_STEP_COUNT = 0x64;

constexpr float OCTREE_ROOT_EXTENT = 1551.36f;

constexpr float OCTREE_LOOSENESS = 1.35f;

void unplace_cells(std::vector<TerrainScatterCell>& cells) {
    for (auto& cell : cells) {
        cell.x = INT32_MIN;
        cell.z = INT32_MIN;
    }
}
}

void Terrain::warn_about_scatter_path(engine::FilePath const& path, char const* format) {
    std::string text;
    path.get_text(text);
    engine::log_warning(format, text.c_str());
}

void Terrain::apply_changes(engine::JobState& job, std::int32_t argument) {
    ASSERT(owner_park != nullptr);
    auto step = job.begin_progress_step(LAYER_STEP_COUNT);
    if (argument == 0) {
        for (auto& slots : scatter_slots) {
            step.set(1, nullptr);
            for (auto& slot : slots) {
                slot.origin_x = INT32_MIN;
                slot.origin_z = INT32_MIN;
                unplace_cells(slot.cells);
            }
        }
        return;
    }
    std::mt19937 random(static_cast<std::uint32_t>(engine::System::milliseconds()));
    for (std::size_t layer = 0; layer != scatter_slots.size(); ++layer) {
        step.set(1, nullptr);
        auto& slots = scatter_slots[layer];
        slots.clear();
        if (static_cast<std::int32_t>(layer) >= layer_count) {
            continue;
        }
        auto const& path = texture_layers[layer].autoplant_object;
        if (!path.text.empty()) {
            load_scatter_slot(job, path, slots, random);
        }
    }
}

void Terrain::load_scatter_slot(engine::JobState& job, engine::FilePath const& path, std::vector<TerrainScatterSlot>& slots, std::mt19937& random) {
    auto load_step = job.begin_progress_step(LOAD_STEP_COUNT);
    load_step.set(1, nullptr);
    std::int32_t load_result = 0;
    auto scene_object = owner_park->load_scene_object(job, path, scatter_load_mode, nullptr, &load_result);
    load_step.set(1, nullptr);
    if (scene_object == nullptr || (scene_object->load_flags & scatter_object_flag) == 0) {
        return;
    }
    auto const& data = scene_object->data;
    if ((data.flags & scene_object_flags::AUTOPLANT) == 0 || data.autoplant_spacing_distance <= 0.0f) {
        warn_about_scatter_path(path, "Auto-Plant: Object '%s' cannot be used as an auto-plant.\n");
        return;
    }
    if ((data.flags & scene_object_flags::world_entity) != 0) {
        warn_about_scatter_path(path, "Auto-Plant: Object '%s' is a world-entity object. This object cannot be used as an auto-plant.\n");
        return;
    }
    TerrainScatterSlot slot;
    slot.scene_object = std::move(scene_object);
    slot.ring_size = SCATTER_RING_SIZE;
    slot.rotation_spread = {.x = engine::radians(data.random_rotation_variation.x),
                            .y = engine::radians(data.random_rotation_variation.y),
                            .z = engine::radians(data.random_rotation_variation.z)};
    auto const scaled_spacing = data.autoplant_spacing_distance * 0.5f * 90.0f;
    auto const variation_distance = data.autoplant_max_distance_variation * scaled_spacing;
    auto const base_distance = scaled_spacing - variation_distance;
    slot.cells.assign(SCATTER_CELL_COUNT, {.x = INT32_MIN, .z = INT32_MIN});
    auto cell_step = job.begin_progress_step(SCATTER_CELL_COUNT);
    auto created_instance = false;
    for (auto& cell : slot.cells) {
        cell_step.set(1, nullptr);
        cell.x = INT32_MIN;
        cell.z = INT32_MIN;
        auto instance_step = job.begin_progress_step(INSTANCE_STEP_COUNT);
        instance_step.set(0x63, nullptr);
        {
            SceneObjectInstanceArguments arguments;
            cell.instance = slot.scene_object->create_instance(&job, &arguments);
        }
        instance_step.set(1, nullptr);
        auto* const instance = cell.instance.get();
        if (instance == nullptr) {
            continue;
        }
        ASSERT((instance->scene_object->data.flags & scene_object_flags::world_entity) == 0);
        auto const sample = random_normal(0.0, 0.55, random);
        if (instance->has_moving_object != 0 && instance->game_object != nullptr) {
            auto const factor = std::min(std::fabs(static_cast<float>(sample)), 1.0f);
            auto const distance = factor * variation_distance + base_distance;
            engine::set_distance_fade(instance->game_object.get(), true, 0.0f, distance * distance);
        } else {
            ASSERT(has_flag(instance->flags, SceneObjectInstanceFlag::scene_entity));
            ASSERT(instance->game_object != nullptr);
        }
        instance->update_transform(&job);
        created_instance = true;
    }
    if (!created_instance) {
        return;
    }
    auto const extent = std::max(std::fabs(data.autoplant_spacing_distance) * 7.0f, 1.55136f);
    auto const depth = engine::octree_depth_for_extent(extent, OCTREE_ROOT_EXTENT, OCTREE_LOOSENESS);
    slot.octree = std::make_unique<engine::Octree>(OCTREE_ROOT_EXTENT, OCTREE_LOOSENESS, depth, 1);
    slot.octree->register_in_engine();
    slots.push_back(std::move(slot));
}

namespace {
constexpr std::size_t LEADING_TEXTURE_COUNT = 1;

constexpr std::size_t VECTORS_PER_LAYER = 2;

constexpr std::size_t TEXTURES_PER_LAYER = 3;

constexpr std::size_t DETAIL_TEXTURE_OFFSET = 1;

constexpr std::size_t BUMP_TEXTURE_OFFSET = 2;

constexpr std::size_t MINIMUM_LAYER_TEXTURE_COUNT = 4;

constexpr std::size_t TEXTURE_COUNT_LIMIT = 0x7ffffffe;

constexpr std::int32_t texture_unit_limit = 16;

constexpr std::int32_t shadow_option = 7;

constexpr std::array<char const*, 4> COMPONENTS = {"x", "y", "z", "w"};

constexpr std::array<char const*, 8> COORDINATE_NAMES = {"iTex2", "iTex2.zwzw", "iTex3", "iTex3.zwzw", "iTex4", "iTex4.zwzw", "iTex5", "iTex5.zwzw"};

struct TerrainLayer {
    engine::Vector3<float> scale;
    float detail_fade_start = 0;
    float detail_fade_end = 0;
    bool has_detail = false;
    bool has_bump = false;
    float detail_mask_scale = 0;
    bool detail_mask_and_fade = false;

    void add_detail_scales(TerrainValueClusters& clusters) const;
    void append_detail_mask_definitions(std::string& text, TerrainValueClusters const& clusters, std::int32_t layer_number) const;
};

struct PassSetup {
    bool normal_only = false;
    bool diffuse_only = false;
    bool bump_mapping = false;
    std::int32_t special_unit = 0;
    std::int32_t unit_count = 0;

    void append_buffer_setup(std::string& text, std::int32_t unit_total, bool motion_vectors) const;
};

struct TerrainSlots {
    std::array<std::int32_t, MAXIMUM_LAYERS> base;
    std::array<std::int32_t, MAXIMUM_LAYERS> detail;
    std::array<std::int32_t, MAXIMUM_LAYERS> bump;

    void append_layer_definitions(std::string& text, std::span<TerrainLayer const> layers, TerrainValueClusters const& clusters,
                                  bool normal_only) const;
    void append_texture_bindings(std::string& text, std::size_t layer_count, PassSetup const& setup) const;
};

void TerrainLayer::add_detail_scales(TerrainValueClusters& clusters) const {
    clusters.add(scale.y);
    if (detail_mask_and_fade && detail_mask_scale != scale.x) {
        clusters.add(detail_mask_scale);
    }
}

std::int32_t count_units(std::span<TerrainLayer const> layers) {
    std::int32_t units = 1;
    for (auto const& layer : layers) {
        units += 1 + (layer.has_detail ? 1 : 0) + (layer.has_bump ? 1 : 0);
    }
    return units;
}

PassSetup assign_pass_slots(std::span<TerrainLayer const> layers, bool units_exceeded, bool first_attempt, TerrainValueClusters& clusters,
                            TerrainSlots& slots) {
    std::int32_t unit = 1;
    if (units_exceeded && first_attempt) {
        auto any_bump = false;
        for (std::size_t index = 0; index < layers.size(); ++index) {
            if (!layers[index].has_bump) {
                continue;
            }
            slots.bump[index] = unit;
            clusters.add(layers[index].scale.z);
            ++unit;
            any_bump = true;
        }
        return {.normal_only = true, .diffuse_only = false, .bump_mapping = any_bump, .special_unit = 0, .unit_count = unit};
    }
    if (units_exceeded) {
        unit = 0;
        for (std::size_t index = 0; index < layers.size(); ++index) {
            slots.base[index] = unit;
            clusters.add(layers[index].scale.x);
            if (layers[index].has_detail) {
                slots.detail[index] = unit + 1;
                layers[index].add_detail_scales(clusters);
                unit += 2;
            } else {
                unit += 1;
            }
        }
        return {.normal_only = false, .diffuse_only = true, .bump_mapping = false, .special_unit = -1, .unit_count = unit};
    }
    auto any_bump = false;
    for (std::size_t index = 0; index < layers.size(); ++index) {
        slots.base[index] = unit;
        clusters.add(layers[index].scale.x);
        auto next = unit + 1;
        if (layers[index].has_detail) {
            slots.detail[index] = next;
            layers[index].add_detail_scales(clusters);
            next = unit + 2;
        }
        if (layers[index].has_bump) {
            slots.bump[index] = next;
            clusters.add(layers[index].scale.z);
            unit = next + 1;
            any_bump = true;
        } else {
            unit = next;
        }
    }
    return {.normal_only = false, .diffuse_only = false, .bump_mapping = any_bump, .special_unit = 0, .unit_count = unit};
}

void append_intensity_assignment(std::string& assignment, std::size_t layer) {
    auto const index = static_cast<std::int32_t>((layer >> 1) + 1);
    engine::append_formatted_text(assignment, "t1.%s = iIntensities%d.%s; ", COMPONENTS[layer & 3], index, COMPONENTS[layer & 1]);
    engine::append_formatted_text(assignment, "t2.%s = iIntensities%d.%s; ", COMPONENTS[layer & 3], index, COMPONENTS[(layer & 1) + 2]);
}

void append_intensity_assignments(std::string& text, std::size_t layer_count) {
    std::string assignment;
    if (layer_count != 0) {
        if (layer_count <= 3) {
            assignment.append("t1 = 0; t2 = 0; ");
        }
        for (std::size_t layer = 0; layer < std::min<std::size_t>(layer_count, 4); ++layer) {
            append_intensity_assignment(assignment, layer);
        }
    }
    text.append("define_vp(\"VP_LAYER1234_INTENSITY_ASSIGNMENT\", \"");
    text.append(assignment);
    text.append("\");\n");
    if (layer_count < 5) {
        return;
    }
    assignment.clear();
    for (std::size_t layer = 4; layer < layer_count; ++layer) {
        if (layer_count <= 7 && layer == 4) {
            assignment.append("t1 = 0; t2 = 0; ");
        }
        append_intensity_assignment(assignment, layer);
    }
    text.append("define_vp(\"VP_LAYER5678_INTENSITY_ASSIGNMENT\", \"");
    text.append(assignment);
    text.append("\");\n");
}

void append_texture_repeats(std::string& text, TerrainValueClusters const& clusters) {
    if (clusters.size() == 0) {
        return;
    }
    engine::append_formatted_text(text, "define_vp(\"TEX_REPEATS1\", \"{%g,%g,%g,%g}\");\n", static_cast<double>(clusters.value_or_zero(0)),
                                  static_cast<double>(clusters.value_or_zero(1)), static_cast<double>(clusters.value_or_zero(2)),
                                  static_cast<double>(clusters.value_or_zero(3)));
    text.append("define_fp(\"TEX_REPEATS1\");\n");
    if (clusters.size() < 5) {
        return;
    }
    engine::append_formatted_text(text, "define_vp(\"TEX_REPEATS2\", \"{%g,%g,%g,%g}\");\n", static_cast<double>(clusters.value_or_zero(4)),
                                  static_cast<double>(clusters.value_or_zero(5)), static_cast<double>(clusters.value_or_zero(6)),
                                  static_cast<double>(clusters.value_or_zero(7)));
    text.append("define_fp(\"TEX_REPEATS2\");\n");
    if (clusters.size() < 9) {
        return;
    }
    text.append("define_vp(\"TEX_UNIVERSALREPEATS\");\n");
    text.append("define_fp(\"TEX_UNIVERSALREPEATS\");\n");
}

void append_coordinates(std::string& text, TerrainValueClusters const& clusters, float scale, std::int32_t layer_number, char const* kind) {
    std::string prefix;
    std::string coordinates;
    auto const index = clusters.index_from_value(scale);
    if (static_cast<std::uint32_t>(index) < COORDINATE_NAMES.size()) {
        coordinates.assign(COORDINATE_NAMES[static_cast<std::size_t>(index)]);
    } else {
        engine::format_text(prefix, "tUniTC.xy = iTex6 * %g + tUniTC.zwzw;", static_cast<double>(scale));
        coordinates.assign("tUniTC");
    }
    engine::append_formatted_text(text, "define_fp(\"LAYER%d_%s_COORDS\", \"", layer_number, kind);
    text.append(coordinates);
    text.append("\");\n");
    engine::append_formatted_text(text, "define_fp(\"LAYER%d_%s_COORDS_PREFIX\", \"", layer_number, kind);
    text.append(prefix);
    text.append("\");\n");
}

void TerrainLayer::append_detail_mask_definitions(std::string& text, TerrainValueClusters const& clusters, std::int32_t layer_number) const {
    if (!detail_mask_and_fade) {
        return;
    }
    auto const fade_factor = detail_fade_end > detail_fade_start ? static_cast<double>(1.0f / (detail_fade_end - detail_fade_start)) : 0.0;
    std::string mode;
    engine::format_text(mode, "{%g, %g, 0, 0}", static_cast<double>(detail_fade_start), fade_factor);
    text.append("define_vp(\"DETAIL_MASK_MODE\");\n");
    text.append("define_fp(\"DETAIL_MASK_MODE\");\n");
    engine::append_formatted_text(text, "define_fp(\"LAYER%d_DETAIL_MASK_MODE\", \"", layer_number);
    text.append(mode);
    text.append("\");\n");
    if (detail_mask_scale != scale.x) {
        append_coordinates(text, clusters, detail_mask_scale, layer_number, "DETAILMASK");
    }
}

void TerrainSlots::append_layer_definitions(std::string& text, std::span<TerrainLayer const> layers, TerrainValueClusters const& clusters,
                                            bool normal_only) const {
    for (std::size_t index = 0; index < layers.size(); ++index) {
        auto const layer_number = static_cast<std::int32_t>(index + 1);
        engine::append_formatted_text(text, "define_fp(\"LAYER%d\");\n", layer_number);
        ASSERT(normal_only || base[index] != -1);
        if (base[index] != -1) {
            engine::append_formatted_text(text, "define_fp(\"LAYER%d_BASETEX\", \"%d\");\n", layer_number, base[index]);
            append_coordinates(text, clusters, layers[index].scale.x, layer_number, "BASE");
        }
        if (detail[index] != -1) {
            engine::append_formatted_text(text, "define_fp(\"LAYER%d_DETAILTEX\", \"%d\");\n", layer_number, detail[index]);
            append_coordinates(text, clusters, layers[index].scale.y, layer_number, "DETAIL");
            layers[index].append_detail_mask_definitions(text, clusters, layer_number);
        }
        if (bump[index] != -1) {
            engine::append_formatted_text(text, "define_fp(\"LAYER%d_BUMPTEX\", \"%d\");\n", layer_number, bump[index]);
            append_coordinates(text, clusters, layers[index].scale.z, layer_number, "BUMP");
        }
    }
}

void append_vertex_inputs(std::string& text, std::size_t layer_count) {
    text.append("define_vp(\"POSINPUT\", \"vertex.attrib[0]\");\n");
    text.append("define_vp(\"MORPHINPUT\", \"vertex.attrib[1]\");\n");
    if (layer_count == 0) {
        return;
    }
    text.append("define_vp(\"INTENSITYINPUT1\", \"vertex.attrib[2]\");\n");
    if (layer_count < 3) {
        return;
    }
    text.append("define_vp(\"INTENSITYINPUT2\", \"vertex.attrib[3]\");\n");
    if (layer_count < 5) {
        return;
    }
    text.append("define_vp(\"INTENSITYINPUT3\", \"vertex.attrib[4]\");\n");
    if (layer_count < 7) {
        return;
    }
    text.append("define_vp(\"INTENSITYINPUT4\", \"vertex.attrib[5]\");\n");
}

void TerrainSlots::append_texture_bindings(std::string& text, std::size_t layer_count, PassSetup const& setup) const {
    for (std::int32_t unit = 0; unit < setup.unit_count; ++unit) {
        auto texture_index = setup.special_unit == unit ? 0 : -1;
        if (layer_count != 0 && setup.special_unit != unit) {
            texture_index = -1;
            for (std::size_t layer = 0; layer < layer_count; ++layer) {
                auto const first_texture = static_cast<std::int32_t>(LEADING_TEXTURE_COUNT + layer * TEXTURES_PER_LAYER);
                if (base[layer] == unit) {
                    texture_index = first_texture;
                    break;
                }
                if (detail[layer] == unit) {
                    texture_index = first_texture + DETAIL_TEXTURE_OFFSET;
                    break;
                }
                if (bump[layer] == unit) {
                    texture_index = first_texture + BUMP_TEXTURE_OFFSET;
                    break;
                }
            }
        }
        text.append(unit == 0 ? "startTex();\n" : "nextTex();\n");
        if (texture_index != -1) {
            engine::append_formatted_text(text, "bindMapTex(tex%d);\n", texture_index);
        }
    }
}

void append_start_pass(std::string& text, std::size_t layer_count) {
    text.append("startPass(\"deferredPass\", attrib0=array0, attrib1=array1");
    if (layer_count != 0) {
        engine::append_formatted_text(text, ", attrib2=array%d", 2);
    }
    if (layer_count >= 3) {
        engine::append_formatted_text(text, ", attrib3=array%d", 3);
    }
    if (layer_count >= 5) {
        engine::append_formatted_text(text, ", attrib4=array%d", 4);
    }
    if (layer_count >= 7) {
        engine::append_formatted_text(text, ", attrib5=array%d", 5);
    }
    text.append(")\n");
}

void PassSetup::append_buffer_setup(std::string& text, std::int32_t unit_total, bool motion_vectors) const {
    text.append("depthFunc(EQUAL);\n");
    text.append("define(\"DEFERRED\");\n");
    engine::append_formatted_text(text, "setNumColorBuffers(%d);\n", motion_vectors ? 5 : 4);
    if (normal_only) {
        text.append("define_fp(\"DEFERRED_NORMAL_PASS\");\n");
        engine::append_formatted_text(text, "colorMask(%d, false, false, false, false);\n", 0);
    } else if (diffuse_only) {
        text.append("define_fp(\"DEFERRED_DIFFUSE_PASS\");\n");
        engine::append_formatted_text(text, "colorMask(%d, false, false, false, false);\n", 2);
        engine::append_formatted_text(text, "colorMask(%d, false, false, false, false);\n", 3);
        engine::append_formatted_text(text, "colorMask(%d, false, false, false, false);\n", 1);
        if (motion_vectors) {
            engine::append_formatted_text(text, "colorMask(%d, false, false, false, false);\n", 4);
        }
    } else {
        ASSERT(unit_total < texture_unit_limit + 1);
        text.append("define_fp(\"DEFERRED_ALL\");\n");
    }
    engine::append_formatted_text(text, "define_fp(\"DEFERRED_NORMAL_BUF\", \"%d\");\n", 2);
    engine::append_formatted_text(text, "define_fp(\"DEFERRED_SPECULAR_BUF\", \"%d\");\n", 3);
    engine::append_formatted_text(text, "define_fp(\"DEFERRED_DIFAMB_BUF\", \"%d\");\n", 0);
    engine::append_formatted_text(text, "define_fp(\"DEFERRED_EMISSION_BUF\", \"%d\");\n", 1);
    if (motion_vectors) {
        engine::append_formatted_text(text, "define_fp(\"DEFERRED_MOTIONVEC_BUF\", \"%d\");\n", 4);
    }
    text.append("noDepthWrite();\n");
    text.append("define_fp(\"DEFERRED_COMPRESSED_NORMALS\");\n");
    if (bump_mapping) {
        text.append("define(\"BUMPMAPPING\");\n");
    }
    if (!diffuse_only) {
        engine::append_formatted_text(text, "define(\"NORMALMAP\", \"%d\");\n", 0);
        text.append("define_fp(\"FP_NORMALMAP_COMPRESSED_2BYTE\");\n");
    }
}

void append_deferred_pass(std::string& text, std::span<TerrainLayer const> layers, std::int32_t unit_total, bool units_exceeded, bool first_attempt,
                          bool motion_vectors) {
    auto const layer_count = layers.size();
    TerrainValueClusters clusters;
    TerrainSlots slots;
    slots.base.fill(-1);
    slots.detail.fill(-1);
    slots.bump.fill(-1);
    auto const setup = assign_pass_slots(layers, units_exceeded, first_attempt, clusters, slots);
    clusters.sort_by_count_descending();
    append_start_pass(text, layer_count);
    text.append("{\n");
    setup.append_buffer_setup(text, unit_total, motion_vectors);
    append_intensity_assignments(text, layer_count);
    append_texture_repeats(text, clusters);
    slots.append_layer_definitions(text, layers, clusters, setup.normal_only);
    append_vertex_inputs(text, layer_count);
    if (engine::core_profile_context()) {
        text.append("define_fp(\"RENDERER_NEW_TEX_FORMATS\");\n");
    }
    engine::append_shader_program_binding(text, "      ", "base:data/shaders/terrain/terrain_universalfp.nlvp", "base:data/shaders/terrain/terrain_universalfp.nlfp");
    text.append(setup.diffuse_only ? "setVertexProgramEnvParamsFromQueueParams(2);\n" : "setVertexProgramEnvParamsFromQueueParams(3);\n");
    if (setup.bump_mapping) {
        std::string fading;
        engine::append_formatted_text(fading, "{%g, %g, 0, 0}", 0x1.29e412p-7, 0x1.5d1746p0);
        text.append("define_vp(\"NEEDS_SPEC_FADING\", \"");
        text.append(fading);
        text.append("\");\n");
    }
    slots.append_texture_bindings(text, layer_count, setup);
    text.append("}\n");
}

void append_depth_passes(std::string& text, std::int32_t shadow_quality) {
    text.append("startPass(\"depthTexturePass\", attrib0=array0, attrib1=array1)\n");
    text.append("{\n");
    text.append("define_fp(\"DEFERRED\");\n");
    text.append("stencilTest\n");
    text.append("{\n");
    text.append("stencilOp(keep, keep, replace);\n");
    text.append("stencilFunc(always, 29, 255);\n");
    text.append("}\n");
    text.append("   depthFunc(LESS);\n");
    engine::append_shader_program_binding(text, "      ", "base:data/shaders/terrain/terrain_depthtexturepassfp.nlvp", "base:data/shaders/terrain/terrain_depthtexturepassfp.nlfp");
    text.append("    setVertexProgramEnvParamsFromQueueParams(2);\n");
    text.append("  }\n");
    if (shadow_quality >= 1) {
        text.append("  startPass(\"depthShadowPass\", attrib0=array0, attrib1=array1)\n");
        text.append("  {\n");
        engine::append_shader_program_binding(text, "      ", "base:data/shaders/terrain/terrain_depthshadowpassfp.nlvp", "base:data/shaders/terrain/terrain_depthshadowpassfp.nlfp");
        text.append("    depthFunc(LESS);\n");
        text.append("    setVertexProgramEnvParamsFromQueueParams(2);\n");
        text.append("    colorMask(0, false, false, false, false);\n");
        text.append("  }\n");
    }
    text.append("}\n");
}
}

bool Terrain::matches_entry(engine::Material const& material, std::vector<std::shared_ptr<engine::Texture>> const& textures,
                             std::vector<engine::Vector4<float>> const& layer_vectors) {
    if (material.extra_texture_count() != textures.size()) {
        return false;
    }
    if (material.extra_vector_count() != layer_vectors.size()) {
        return false;
    }
    for (std::size_t index = 0; index < textures.size(); ++index) {
        if (material.extra_texture(index)->get() != textures[index].get()) {
            return false;
        }
    }
    for (std::size_t index = 0; index < layer_vectors.size(); ++index) {
        auto const vector = material.extra_vector(index);
        auto const& expected = layer_vectors[index];
        if (!(vector.x == expected.x && vector.y == expected.y && vector.z == expected.z && vector.w == expected.w)) {
            return false;
        }
    }
    return true;
}

std::shared_ptr<TerrainShaderEntry> Terrain::build_shader(engine::JobState& job, std::vector<std::shared_ptr<engine::Texture>>& textures,
                                                          std::vector<engine::Vector4<float>> const& layer_vectors) {
    for (auto const& cached : shader_entries) {
        auto entry = cached.lock();
        if (entry == nullptr) {
            continue;
        }
        auto const* const candidate = static_cast<engine::Material const*>(entry->key.get());
        if (!matches_entry(*candidate, textures, layer_vectors)) {
            continue;
        }
        return entry;
    }
    auto material = engine::Material::create();
    material->reserve_extra_textures(textures.size());
    for (auto const& texture : textures) {
        material->add_extra_texture(texture);
    }
    material->reserve_extra_vectors(layer_vectors.size());
    for (auto const& vector : layer_vectors) {
        material->add_extra_vector(vector);
    }
    auto const state_flags = this->state_flags;
    engine::ShaderSource source;
    {
        engine::ClassicLocaleScope locale;
        auto const shadow_quality = engine::engine_value(shadow_option);
        auto const motion_vectors = engine::motion_vectors_supported();
        auto const texture_count = std::min<std::size_t>(material->extra_texture_count(), TEXTURE_COUNT_LIMIT);
        auto const layer_count = texture_count >= MINIMUM_LAYER_TEXTURE_COUNT ? (texture_count - MINIMUM_LAYER_TEXTURE_COUNT) / TEXTURES_PER_LAYER + 1 : 0;
        ASSERT(layer_count <= MAXIMUM_LAYERS);
        std::array<TerrainLayer, MAXIMUM_LAYERS> layer_storage{};
        for (std::size_t index = 0; index < layer_count; ++index) {
            auto const scale = material->extra_vector(index * VECTORS_PER_LAYER);
            auto const detail_mask = material->extra_vector(index * VECTORS_PER_LAYER + 1);
            auto const first_texture = LEADING_TEXTURE_COUNT + index * TEXTURES_PER_LAYER;
            layer_storage[index] = {.scale = {.x = scale.x, .y = scale.y, .z = scale.z},
                                    .detail_fade_start = detail_mask.y,
                                    .detail_fade_end = detail_mask.z,
                                    .has_detail = material->extra_texture(first_texture + DETAIL_TEXTURE_OFFSET)->get() != nullptr,
                                    .has_bump = material->extra_texture(first_texture + BUMP_TEXTURE_OFFSET)->get() != nullptr,
                                    .detail_mask_scale = detail_mask.w,
                                    .detail_mask_and_fade = detail_mask.x != 0.0f};
        }
        source.text.assign("nl3drenderprogram.1.0\n");
        source.text.append("{\n");
        source.text.append("float3 array0 = pos;\n");
        source.text.append("float2 array1 = {additional0.x, additional0.y};\n");
        if (layer_count != 0) {
            source.text.append("ubyte4 array2 = {additional1.x, additional2.x, additional11.x, additional12.x};\n");
        }
        if (layer_count >= 3) {
            source.text.append("ubyte4 array3 = {additional3.x, additional4.x, additional13.x, additional14.x};\n");
        }
        if (layer_count >= 5) {
            source.text.append("ubyte4 array4 = {additional5.x, additional6.x, additional15.x, additional16.x};\n");
        }
        if (layer_count >= 7) {
            source.text.append("ubyte4 array5 = {additional7.x, additional8.x, additional17.x, additional18.x};\n");
        }
        source.text.append("sortvalue = ");
        source.text.append(std::to_string(2u));
        source.text.append(";\n");
        auto const layers = std::span<TerrainLayer const>(layer_storage.data(), layer_count);
        auto const unit_total = count_units(layers);
        auto const units_exceeded = unit_total > texture_unit_limit;
        auto first_attempt = true;
        do {
            append_deferred_pass(source.text, layers, unit_total, units_exceeded, first_attempt, motion_vectors);
            auto const repeat = units_exceeded && first_attempt;
            first_attempt = false;
            if (!repeat) {
                break;
            }
        } while (true);
        append_depth_passes(source.text, shadow_quality);
        material->set_shader_source_moved(source);
    }
    auto flags = has_flag(state_flags, TerrainState::pooling_disabled) ? engine::ShaderFlag{} : engine::ShaderFlag::shader_vertex_buffer;
    engine::FilePath const directory;
    auto created = engine::create_material_shader(job, material.get(), directory, nullptr, &flags, 0);
    if (created == nullptr) {
        material.reset();
        created.reset();
        job.log_files();
        throw engine::TerminateProgramException("Cannot create terrain shader");
    }
    auto entry = std::make_shared<TerrainShaderEntry>();
    entry->key = engine::IntrusivePointer<engine::RefObject>::retained(material.get());
    entry->shader = created;
    shader_entries.push_back(entry);
    return entry;
}

namespace {
constexpr std::size_t FULL_RESOLUTION_POOL_LIMIT = 0xa;

constexpr std::size_t HALF_RESOLUTION_POOL_LIMIT = 0xc;
}

engine::VertexBufferWriter Terrain::allocate_tile_vertices(engine::RendererContext* context, std::shared_ptr<engine::Shader> const* shader, bool half_resolution,
                                                           bool cached, std::int32_t vertex_count, TerrainVertexAllocation* allocation,
                                                           std::int32_t* first_vertex) {
    allocation->option = 0;
    auto const exclusive = has_flag(state_flags, TerrainState::pooling_disabled);
    auto const unpooled = exclusive || cached;
    std::vector<TerrainPooledBuffer>* pool = nullptr;
    auto creates_exclusive_buffer = exclusive;
    if (!unpooled) {
        pool = half_resolution ? &half_resolution_buffers : &full_resolution_buffers;
        auto const pool_limit = half_resolution ? HALF_RESOLUTION_POOL_LIMIT : FULL_RESOLUTION_POOL_LIMIT;
        auto const pool_is_empty = pool->empty();
        for (auto const& entry : *pool) {
            auto const buffer = entry.buffer;
            if (entry.shader.get() != shader->get()) {
                continue;
            }
            auto const& format = (*shader)->setup.vertex_format;
            if (!buffer->format.equals(format)) {
                continue;
            }
            auto const used = static_cast<std::int64_t>(buffer->vertex_count);
            auto const requested = static_cast<std::int64_t>(vertex_count);
            auto const quotient = requested == 0 ? std::uint64_t{0} : static_cast<std::uint64_t>(used) / static_cast<std::uint64_t>(requested);
            auto const total = static_cast<std::uint64_t>(used + requested);
            if (quotient < pool_limit && (total >> 16) == 0) {
                auto writer = buffer->allocate_vertices(context, vertex_count, first_vertex);
                allocation->buffer = buffer;
                return writer;
            }
        }
        if (!pool_is_empty) {
            creates_exclusive_buffer = has_flag(state_flags, TerrainState::pooling_disabled);
        }
    }
    if (creates_exclusive_buffer) {
        allocation->buffer = engine::create_pooled_vertex_buffer(*shader, static_cast<std::uint16_t>(vertex_count), 0);
        auto writer = allocation->buffer->allocate_vertices(context, vertex_count, first_vertex);
        allocation->option = cached ? 0 : *first_vertex;
        return writer;
    }
    allocation->buffer = (*shader)->create_vertex_buffer();
    auto writer = allocation->buffer->allocate_vertices(context, vertex_count, first_vertex);
    if (!unpooled) {
        pool->emplace_back(TerrainPooledBuffer{.buffer = allocation->buffer, .shader = *shader});
    }
    return writer;
}

void Terrain::release_shader_entry(std::shared_ptr<TerrainShaderEntry>& entry, std::shared_ptr<engine::Shader>& shader) {
    entry.reset();
    std::erase_if(shader_entries, [](std::weak_ptr<TerrainShaderEntry> const& cached) { return cached.expired(); });
    shader.reset();
}

namespace {
void erase_pooled_buffer(std::vector<TerrainPooledBuffer>& pool, engine::VertexBuffer* buffer) {
    for (std::size_t index = 0; index != pool.size(); ++index) {
        if (pool[index].buffer.get() != buffer) {
            continue;
        }
        if (index < pool.size() - 1) {
            pool[index] = pool.back();
        }
        pool.pop_back();
        return;
    }
}
}

void Terrain::release_texture_entry(std::shared_ptr<engine::VertexBuffer>& vertex_buffer, std::int32_t first, std::int32_t count) {
    auto* const buffer = vertex_buffer.get();
    buffer->release_range(first, count);
    if (buffer->is_entirely_free()) {
        erase_pooled_buffer(full_resolution_buffers, buffer);
        erase_pooled_buffer(half_resolution_buffers, buffer);
    }
    vertex_buffer.reset();
}

bool Terrain::is_vertex_selected(TerrainGridIndex const* index) const {
    return (vertices[vertex_count_z * index->x + index->z].flags & vertex_selected_flag) != 0;
}

void Terrain::set_vertex_selected(TerrainGridIndex index, bool selected) {
    auto& vertex = vertices[vertex_count_z * index.x + index.z];
    auto const flags = vertex.flags;
    if ((flags & vertex_selected_flag) == static_cast<std::uint8_t>(selected)) {
        return;
    }
    vertex.flags = static_cast<std::uint8_t>((flags & ~vertex_selected_flag) | static_cast<std::uint8_t>(selected));
    auto const influence_size = modify_influence_size;
    if (influence_size < 1) {
        return;
    }
    auto const half = influence_size / 2;
    auto const last_x = vertex_count_x - 1;
    auto const last_z = vertex_count_z - 1;
    auto const first_x = clamped_index(index.x - half, last_x);
    auto const first_z = clamped_index(index.z - half, last_z);
    auto const range_last_x = clamped_index(half + index.x, last_x);
    auto const range_last_z = clamped_index(half + index.z, last_z);
    extend_soft_selection(first_x, first_z, range_last_x, range_last_z, influence_size);
}

namespace {
constexpr std::uint8_t water_tile_flag = 0x4;

constexpr std::uint32_t ENTITY_PARAMETER_COUNT = 2;

constexpr float SURFACE_EXTENT = 768.0f;

constexpr float SURFACE_FLOOR = -50.0f;

constexpr auto first_pass_vertex_flags = engine::DynamicVertexFlag::position;

constexpr auto second_pass_vertex_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::float_color;

constexpr auto cutout_vertex_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::packed_color;

struct PrismVertex {
    std::size_t corner;
    bool upper;
};

constexpr std::array<PrismVertex, 24> PRISM_VERTICES = {{
    {0, false}, {1, false}, {2, false}, {0, true},  {1, true},  {2, true},  {0, false}, {0, true},
    {1, true},  {0, false}, {1, true},  {1, false}, {1, false}, {1, true},  {2, true},  {1, false},
    {2, true},  {2, false}, {2, false}, {2, true},  {0, true},  {2, false}, {0, true},  {0, false},
}};

std::int32_t axis_level_offset(std::int32_t distance) {
    return (distance < 0 ? -distance : distance) - (distance != 0 ? 1 : 0);
}

std::int32_t clamped_level(std::int32_t level, std::int32_t level_count) {
    return level < level_count ? level : level_count - 1;
}
}

engine::IndexSlice const& Terrain::mesh_index_slice(std::int32_t level, std::uint32_t mask) const {
    return mesh_index_slices[static_cast<std::size_t>(static_cast<std::ptrdiff_t>(level) * 16 + mask)];
}

void Terrain::render_water_below(engine::ViewState* view_state, bool first_pass) {
    auto& terrain = *this;
    auto const& view = *view_state;
    auto const spacing = terrain.vertex_spacing;
    auto const scale_x = static_cast<float>(0.5 * spacing);
    auto const scale_z = static_cast<float>(-0.5 * spacing);
    auto const half_span = static_cast<float>(terrain.tile_span / 2);
    engine::AxisAlignedBoundingBox box = {
        .center = {.x = 0.0f, .y = 0.0f, .z = 0.0f},
        .half_extents = {.x = std::fabs(scale_x) * half_span, .y = 0.23f, .z = std::fabs(scale_z) * half_span},
    };
    if (terrain.tile_count_x < 1) {
        return;
    }
    if (terrain.tile_count_z < 1) {
        return;
    }
    auto* const layout = terrain.mesh_layouts[first_pass ? 1 : 0].get();
    auto const origin_x = static_cast<float>(static_cast<double>(static_cast<float>(1 - terrain.vertex_count_x) * 0.5f) * spacing);
    auto const origin_z = static_cast<float>(static_cast<double>(static_cast<float>(terrain.vertex_count_z - 1) * 0.5f) * spacing);
    auto const x_span = spacing * static_cast<double>(terrain.vertex_count_x - 1);
    auto const tile_width = spacing * static_cast<double>(terrain.tile_size);
    auto const camera_tile_x = static_cast<std::int32_t>((x_span * 0.5 + static_cast<double>(view.camera_position.x)) / tile_width);
    auto const z_span = spacing * static_cast<double>(terrain.vertex_count_z - 1);
    auto const camera_tile_z = static_cast<std::int32_t>((z_span * 0.5 + static_cast<double>(-view.camera_position.z)) / tile_width);
    auto const height_levels = static_cast<std::int32_t>(std::sqrt(std::fabs(view.camera_position.y)) * 0.25f);
    auto const level_count = terrain.mesh_level_count;
    auto const half_tile_span = terrain.tile_span / 2;
    bool object_set = false;
    for (std::int32_t x = 0; x != terrain.tile_count_x; ++x) {
        auto const row_offset = terrain.tile_span * x;
        auto const x_product = scale_x * static_cast<float>(row_offset + half_tile_span);
        box.center.x = x_product + origin_x;
        auto const x_level_base = height_levels + axis_level_offset(camera_tile_x - x);
        auto const minus_x_offset = axis_level_offset(camera_tile_x - (x - 1));
        auto const plus_x_offset = axis_level_offset(camera_tile_x - (x + 1));
        for (std::int32_t z = 0; z != terrain.tile_count_z; ++z) {
            auto const& tile = *terrain.tiles[static_cast<std::int64_t>(x) * terrain.tile_count_z + z];
            if ((tile.resolution_flags & water_tile_flag) == 0) {
                continue;
            }
            auto const column_offset = terrain.tile_span * z;
            auto const z_product = scale_z * static_cast<float>(column_offset + half_tile_span);
            box.center.z = z_product + origin_z;
            auto plane_mask = view.active_plane_mask;
            if (!view.intersects_axis_aligned_box(box, plane_mask)) {
                continue;
            }
            if (!object_set) {
                engine::set_current_render_object(terrain.scene_object.get());
            }
            auto const z_offset = axis_level_offset(camera_tile_z - z);
            auto const level = clamped_level(x_level_base + z_offset, level_count);
            auto const minus_x_level = clamped_level(height_levels + z_offset + minus_x_offset, level_count);
            auto const plus_x_level = clamped_level(height_levels + z_offset + plus_x_offset, level_count);
            auto const forward_z_level = clamped_level(x_level_base + axis_level_offset(camera_tile_z - 1 - z), level_count);
            auto const backward_z_level = clamped_level(x_level_base + axis_level_offset(camera_tile_z - z + 1), level_count);
            std::uint32_t mask = minus_x_level > level ? 1 : 0;
            mask |= plus_x_level > level ? 2 : 0;
            mask |= forward_z_level > level ? 4 : 0;
            mask |= backward_z_level > level ? 8 : 0;
            object_set = true;
            auto const& slice = terrain.mesh_index_slice(level, mask);
            if (slice.count == 0) {
                continue;
            }
            auto const parameters = engine::take_entity_parameters(ENTITY_PARAMETER_COUNT);
            auto& values = parameters->values;
            values[0] = {.x = static_cast<float>(row_offset), .y = 0.0f, .z = static_cast<float>(column_offset), .w = 0.0f};
            values[1] = {.x = scale_x, .y = scale_z, .z = origin_x, .w = origin_z};
            engine::submit_index_slice(layout, &slice, parameters.get(), 0);
        }
    }
    if (object_set) {
        engine::current_render_objects[1] = nullptr;
    }
}

void Terrain::render_water_surface(engine::RendererContext* context, engine::ViewState* view_state, bool first_pass, bool reflection_pass) {
    auto& terrain = *this;
    auto const& view = *view_state;
    if (!terrain.water_visible && !(view.camera_position.y < 0) && !has_flag(view.flags, engine::ViewStateFlag::orthographic)) {
        return;
    }
    engine::DynamicDraw* draw = nullptr;
    if (first_pass) {
        auto* const shader = terrain.first_pass_water_shader.get();
        if (shader == nullptr) {
            return;
        }
        auto flags = first_pass_vertex_flags;
        draw = engine::begin_dynamic_draw(context, shader, &flags);
        if (draw == nullptr) {
            return;
        }
    } else {
        auto* const shader = terrain.second_pass_water_shader.get();
        if (shader == nullptr) {
            return;
        }
        auto flags = second_pass_vertex_flags;
        draw = engine::begin_dynamic_draw(context, shader, &flags);
        draw->float_color = {.x = terrain.water_color.x, .y = terrain.water_color.y, .z = terrain.water_color.z, .w = 1.0f};
        draw->current_color_type = engine::VertexColorFormat::floating_point;
    }
    draw->begin_primitives(engine::DynamicPrimitiveType::quads);
    auto const top = reflection_pass ? 100.23f : 0.0f;
    draw->vertex(SURFACE_EXTENT, top, -SURFACE_EXTENT);
    draw->vertex(-SURFACE_EXTENT, top, -SURFACE_EXTENT);
    draw->vertex(-SURFACE_EXTENT, SURFACE_FLOOR, -SURFACE_EXTENT);
    draw->vertex(SURFACE_EXTENT, SURFACE_FLOOR, -SURFACE_EXTENT);
    draw->vertex(-SURFACE_EXTENT, top, -SURFACE_EXTENT);
    draw->vertex(-SURFACE_EXTENT, top, SURFACE_EXTENT);
    draw->vertex(-SURFACE_EXTENT, SURFACE_FLOOR, SURFACE_EXTENT);
    draw->vertex(-SURFACE_EXTENT, SURFACE_FLOOR, -SURFACE_EXTENT);
    draw->vertex(-SURFACE_EXTENT, top, SURFACE_EXTENT);
    draw->vertex(SURFACE_EXTENT, top, SURFACE_EXTENT);
    draw->vertex(SURFACE_EXTENT, SURFACE_FLOOR, SURFACE_EXTENT);
    draw->vertex(-SURFACE_EXTENT, SURFACE_FLOOR, SURFACE_EXTENT);
    draw->vertex(SURFACE_EXTENT, top, SURFACE_EXTENT);
    draw->vertex(SURFACE_EXTENT, top, -SURFACE_EXTENT);
    draw->vertex(SURFACE_EXTENT, SURFACE_FLOOR, -SURFACE_EXTENT);
    draw->vertex(SURFACE_EXTENT, SURFACE_FLOOR, SURFACE_EXTENT);
    draw->end_primitives();
    engine::end_dynamic_draw(draw);
}

void Terrain::render_water_cutout_polygons(engine::RendererContext* context, engine::ViewState* view_state) {
    auto& terrain = *this;
    auto const& view = *view_state;
    auto* const shader = terrain.water_cutout_shader.get();
    if (shader == nullptr) {
        return;
    }
    if (terrain.tiles.empty()) {
        return;
    }
    engine::DynamicDraw* draw = nullptr;
    for (auto const& tile_pointer : terrain.tiles) {
        auto const& tile = *tile_pointer;
        if ((tile.resolution_flags & water_tile_flag) == 0) {
            continue;
        }
        auto plane_mask = view.active_plane_mask;
        if (!view.intersects_axis_aligned_box(tile.water_box, plane_mask)) {
            continue;
        }
        if (draw == nullptr) {
            auto flags = cutout_vertex_flags;
            draw = engine::begin_dynamic_draw(context, shader, &flags);
            draw->begin_primitives(engine::DynamicPrimitiveType::triangles);
        }
        auto const minimum_x = tile.water_box.center.x - tile.water_box.half_extents.x;
        auto const maximum_x = tile.water_box.center.x + tile.water_box.half_extents.x;
        auto const minimum_z = tile.water_box.center.z - tile.water_box.half_extents.z;
        auto const maximum_z = tile.water_box.center.z + tile.water_box.half_extents.z;
        draw->packed_color = 0xffffffffU;
        draw->current_color_type = engine::VertexColorFormat::packed;
        draw->vertex(minimum_x, 0.0f, minimum_z);
        draw->vertex(minimum_x, 0.0f, maximum_z);
        draw->vertex(maximum_x, 0.0f, maximum_z);
        draw->vertex(minimum_x, 0.0f, minimum_z);
        draw->vertex(maximum_x, 0.0f, maximum_z);
        draw->vertex(maximum_x, 0.0f, minimum_z);
        if (tile.water_cutouts.empty()) {
            continue;
        }
        auto const wave_depth = terrain.water.wave_strength * 0.23f;
        auto const near_depth = wave_depth + view.near;
        auto const limit = near_depth + 0.1f;
        auto const height = std::fabs(view.camera_position.y);
        draw->packed_color = 0;
        draw->current_color_type = engine::VertexColorFormat::packed;
        if (!(height < limit)) {
            for (auto const& cutout : tile.water_cutouts) {
                for (auto const& corner : cutout.corners) {
                    draw->vertex(corner.x, 0.0f, corner.y);
                }
            }
            continue;
        }
        auto const lower = 0.0f - wave_depth;
        auto const upper = wave_depth + 0.0f;
        for (auto const& cutout : tile.water_cutouts) {
            for (auto const& vertex : PRISM_VERTICES) {
                auto const& corner = cutout.corners[vertex.corner];
                draw->vertex(corner.x, vertex.upper ? upper : lower, corner.y);
            }
        }
    }
    if (draw == nullptr) {
        return;
    }
    draw->end_primitives();
    engine::end_dynamic_draw(draw);
}

namespace {
constexpr std::int32_t LEVEL_COUNT = 8;

engine::IntrusivePointer<engine::StandardMesh> create_water_grid(std::int32_t side, bool mirrored) {
    auto mesh = engine::create_standard_mesh();
    auto const count = side * side;
    mesh->resize_vertices(count, false);
    mesh->clear_vertices();
    auto& vertices = mesh->vertices;
    std::int32_t index = 0;
    for (std::int32_t row = 0; row != side; ++row) {
        auto const x = mirrored ? static_cast<float>(side - 1 - row) : static_cast<float>(row);
        for (std::int32_t column = 0; column != side; ++column, ++index) {
            vertices[index].position = {.x = x, .y = 0.0f, .z = static_cast<float>(column)};
        }
    }
    mesh->invalidate(engine::MeshInvalidationFlag::geometry);
    return mesh;
}
}

std::shared_ptr<engine::Shader> Terrain::create_water_shader(engine::JobState& job, std::shared_ptr<engine::Shader>& slot,
                                                             engine::IntrusivePointer<engine::Material> (*create_material)(engine::JobState&, WaterTextureSettings const&, float)) {
    if (slot == nullptr) {
        auto& content = job.content();
        auto const saved_warning_flag = content.errors_as_warnings;
        content.errors_as_warnings = true;
        auto const* const park = owner_park;
        auto const wind_azimuth = park != nullptr ? park->environment->wind_azimuth : 90.0f;
        auto material = create_material(job, water, wind_azimuth);
        if (material.get() != nullptr) {
            engine::FilePath directory;
            auto flags = engine::ShaderFlag::shader_vertex_buffer;
            slot = engine::create_material_shader(job, material.get(), directory, nullptr, &flags, 0);
        }
        content.errors_as_warnings = saved_warning_flag;
    }
    return slot;
}

void Terrain::upload_water_mesh(engine::RendererContext* context, engine::StandardMesh& mesh, std::shared_ptr<engine::Shader> const& shader, std::size_t slot) {
    auto& vertex_buffer = water_vertex_buffers[slot];
    vertex_buffer = shader->create_vertex_buffer();
    std::int32_t first_vertex = 0;
    auto writer = vertex_buffer->allocate_vertices(context, mesh.get_vertex_count(), &first_vertex);
    {
        engine::VertexConversionScratch scratch;
        auto const count = mesh.get_vertex_count();
        if (count >= 1) {
            auto const* const vertex_elements = &shader->setup.vertex_elements;
            for (std::int32_t index = 0; index != count; ++index) {
                vertex_elements->write_vertex_attributes(&mesh, &scratch, &writer, index, first_vertex + index, nullptr, nullptr, nullptr, 0);
            }
        }
    }
    vertex_buffer->commit_vertices(context, &writer);
    mesh_layouts[slot] = shader->find_or_create_vertex_input_layout(vertex_buffer, 0);
}

void Terrain::build_water_indices(TerrainIndexList& indices, std::int32_t level, std::int32_t mask) {
    indices.clear();
    auto const size = tile_span;
    append_tile_interior_indices(indices, size, level);
    if ((mask & 1) != 0) {
        append_first_edge_transition_indices(indices, size, level);
    } else {
        append_first_edge_indices(indices, size, level);
    }
    if ((mask & 2) != 0) {
        append_second_edge_transition_indices(indices, size, level);
    } else {
        append_second_edge_indices(indices, size, level);
    }
    if ((mask & 4) != 0) {
        append_third_edge_transition_indices(indices, size, level);
    } else {
        append_third_edge_indices(indices, size, level);
    }
    if ((mask & 8) != 0) {
        append_fourth_edge_transition_indices(indices, size, level);
    } else {
        append_fourth_edge_indices(indices, size, level);
    }
}

void Terrain::append_water_slice(TerrainIndexList& indices, std::int32_t level, std::int32_t mask) {
    auto* const buffer = water_index_buffer.get();
    auto const first_index = buffer->count;
    auto const cache_size = terrain_triangle_cache_size();
    if (cache_size >= 1) {
        engine::tri_list_opt::optimize_terrain_triangle_order(cache_size, indices, "Water");
    }
    auto const added = static_cast<std::uint64_t>(indices.size());
    ASSERT(added + static_cast<std::uint64_t>(static_cast<std::int64_t>(buffer->count)) < static_cast<std::uint64_t>(std::numeric_limits<std::int32_t>::max()));
    buffer->reserve_additional(static_cast<std::int32_t>(added));
    for (auto const index : indices) {
        buffer->push_back(static_cast<std::uint16_t>(index));
    }
    auto& slice = mesh_index_slices[static_cast<std::size_t>(level * EDGE_MASK_COUNT + mask)];
    slice.buffer = buffer;
    slice.count = static_cast<std::uint32_t>(buffer->count - first_index);
    slice.first = static_cast<std::uint32_t>(first_index);
}

void Terrain::fill_water_color(engine::JobState& job) {
    auto const& texture_path = water.diffuse_texture;
    if (texture_path.text.empty()) {
        return;
    }
    auto bitmap = engine::load_bitmap(job, texture_path);
    if (bitmap.get() == nullptr) {
        return;
    }
    engine::BitmapSize const single_pixel{.width = 1, .height = 1};
    bitmap->resize(single_pixel, true, true);
    engine::PackedColor const color{.channels = *bitmap->pixels.get()};
    color.linear_rgb_fractions(water_tint);
    water_color = water_tint;
}

std::shared_ptr<engine::Shader> Terrain::first_water_shader(engine::JobState& job) {
    return create_water_shader(job, water_shaders[0], &create_water_depth_material);
}

std::shared_ptr<engine::Shader> Terrain::second_water_shader(engine::JobState& job) {
    return create_water_shader(job, water_shaders[1], &create_water_forward_material);
}

void Terrain::create_water(engine::JobState& job) {
    auto const first_shader = first_water_shader(job);
    auto const second_shader = second_water_shader(job);
    if (first_shader == nullptr || second_shader == nullptr) {
        return;
    }
    engine::RendererContextAcquisition acquisition(engine::Renderer::instance());
    auto* const context = acquisition.lock.context;
    scene_object.reset(new engine::GameObject(engine::GameObjectFlag{}));
    auto const tile_size = this->tile_size;
    auto const tile_span = tile_size * 2;
    this->tile_span = tile_span;
    if (water_index_buffer != nullptr) {
        water_index_buffer->count = 0;
    } else {
        water_index_buffer = engine::Renderer::instance()->create_index_buffer(false);
    }
    water_index_buffer->lock();
    auto const side = 2 * tile_size + 1;
    auto first_mesh = create_water_grid(side, false);
    auto second_mesh = create_water_grid(side, true);
    upload_water_mesh(context, *first_mesh.get(), first_shader, 0);
    upload_water_mesh(context, *second_mesh.get(), second_shader, 1);
    mesh_level_count = 0;
    {
        TerrainIndexList indices;
        for (std::int32_t level = 0; level != LEVEL_COUNT; ++level) {
            if ((1 << level) > this->tile_span) {
                for (std::int32_t mask = 0; mask != EDGE_MASK_COUNT; ++mask) {
                    mesh_index_slices[static_cast<std::size_t>(level * EDGE_MASK_COUNT + mask)] = {};
                }
                continue;
            }
            mesh_level_count = mesh_level_count + 1;
            for (std::int32_t mask = 0; mask != EDGE_MASK_COUNT; ++mask) {
                build_water_indices(indices, level, mask);
                append_water_slice(indices, level, mask);
            }
        }
    }
    water_index_buffer->unlock();
    first_mesh = {};
    second_mesh = {};
    fill_water_color(job);
}
}
