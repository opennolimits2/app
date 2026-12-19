#include "nolimits/terrain.hpp"

#include "engine/allege.hpp"
#include "engine/bit_matrix.hpp"
#include "engine/color.hpp"
#include "engine/engine_textures.hpp"
#include "engine/entity_parameters.hpp"
#include "engine/face_list.hpp"
#include "engine/file_path.hpp"
#include "engine/game_object.hpp"
#include "engine/index_buffer.hpp"
#include "engine/intersection.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/material.hpp"
#include "engine/occlusion_water_tile.hpp"
#include "engine/partial_texture.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_submission.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_context_acquisition.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shader.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/texture_load_options.hpp"
#include "engine/triangle_split.hpp"
#include "engine/vertex.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/vertex_buffer_writer.hpp"
#include "engine/vertex_conversion_scratch.hpp"
#include "engine/vertex_elements.hpp"
#include "engine/vertex_format.hpp"
#include "engine/vertex_input_layout.hpp"
#include "nolimits/compute_detail_levels_task.hpp"
#include "nolimits/get_terrain_tile_entity_message.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_destruction.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/ref_object_list.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/terrain_fitted_plane.hpp"
#include "nolimits/terrain_plane_fit.hpp"
#include "nolimits/terrain_tile_bands.hpp"
#include "nolimits/terrain_vertex.hpp"
#include "nolimits/terrain_view_job.hpp"
#include "nolimits/tunnel_convex_intersector.hpp"
#include "nolimits/various_types.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

namespace nolimits {
bool TerrainTile::occupancy_overlaps(float first_x, float first_z, float second_x, float second_z) const {
    if (occupancy.width == 0) {
        return false;
    }
    std::int32_t size = 1;
    std::int32_t row_offset = 0xfe;
    for (std::int32_t level = 0; level < 8; ++level) {
        auto const size_float = static_cast<float>(size);
        auto const scaled = [&](float value) {
            auto const cell = static_cast<std::int32_t>(size_float * value);
            auto const upper = cell < size - 1 ? cell : size - 1;
            return cell > 0 ? upper : 0;
        };
        auto const x_low = scaled(first_x);
        auto const z_low = scaled(first_z);
        auto const x_high_raw = scaled(second_x);
        auto const z_high_raw = scaled(second_z);
        auto const z_high = z_low > z_high_raw ? z_low : z_high_raw;
        auto const x_high = x_low > x_high_raw ? x_low : x_high_raw;
        auto const z_count = z_high - z_low + 1;
        auto const z_start = z_low + row_offset;
        bool hit = false;
        for (auto x = x_low; !hit; ++x) {
            auto z = z_start;
            for (std::int32_t remaining = z_count; remaining != 0 && !hit; --remaining, ++z) {
                hit = occupancy.get(x, z);
            }
            if (x == x_high) {
                break;
            }
        }
        if (!hit) {
            return false;
        }
        size <<= 1;
        row_offset -= size;
    }
    return true;
}

void TerrainTile::store_level(void* output, std::uint8_t level) {
    auto* const bytes = static_cast<std::uint8_t*>(output);
    bytes[0] = level;
    bytes[1] = level;
    bytes[2] = level;
    bytes[3] = 0xff;
}

std::uint32_t TerrainTile::channel_shift(std::int8_t channel) {
    return (static_cast<std::uint32_t>(channel) * 4) & 0x1f;
}

TerrainGridIndex TerrainTile::grid_index_of_tile_vertex(std::int32_t vertex_index) const {
    auto const& owner = *terrain;
    auto const side = owner.tile_vertex_count;
    auto const local = owner.tile_vertex_grid_indices[static_cast<std::uint32_t>(vertex_index)];
    auto const row = local / side;
    auto const column = local - row * side;
    return {.x = origin_x + row, .z = origin_z + column};
}

void TerrainTile::tile_vertex(std::int32_t vertex_index, engine::Vertex& vertex, bool position_only) const {
    auto const& owner = *terrain;
    owner.checked_tile_vertex(vertex_index);
    auto const grid = grid_index_of_tile_vertex(vertex_index);
    auto const global = owner.vertex_count_z * grid.x + grid.z;
    vertex.position.x = static_cast<float>(static_cast<double>(grid.x) * owner.vertex_spacing - owner.half_size_x);
    vertex.position.y = owner.vertices[global].decoded_height();
    vertex.position.z = static_cast<float>(owner.half_size_z - static_cast<double>(grid.z) * owner.vertex_spacing);
    if (position_only) {
        return;
    }
    owner.vertex_normal(grid, vertex.normal, nullptr);
    vertex.color = 0xffffffff;
    vertex.texture_coordinates[0] = {.x = vertex.position.x, .y = -vertex.position.z};
    vertex.texture_coordinates[1] = {};
}

std::int32_t TerrainTile::TileMesh::get_vertex_count() const {
    return tile->mesh_vertex_count;
}

std::int32_t TerrainTile::IntersectFaceList::face_count() const {
    return static_cast<std::int32_t>(faces.size());
}

engine::StandardFace* TerrainTile::IntersectFaceList::face(std::int32_t index) const {
    auto const count = faces.size();
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, count);
    return const_cast<engine::StandardFace*>(faces.data()) + position;
}

void TerrainTile::TileMesh::get_vertex(std::int32_t index, engine::Vertex* output) const {
    if (!tile->is_intersect_mode()) {
        tile->tile_vertex(index, *output, false);
        return;
    }
    *output = tile->intersect_mesh->checked_vertex(index).vertex;
}

void TerrainTile::TileMesh::get_vertex_position(std::int32_t index, engine::Vector3<float>* output) const {
    if (!tile->is_intersect_mode()) {
        engine::Vertex terrain_vertex;
        tile->tile_vertex(index, terrain_vertex, true);
        *output = terrain_vertex.position;
        return;
    }
    *output = tile->intersect_mesh->checked_vertex(index).vertex.position;
}

bool TerrainTile::TileMesh::get_vertex_attribute(engine::MeshAttributeType type, std::int32_t attribute, std::int32_t index, void* output) const {
    if (!tile->is_intersect_mode()) {
        return tile->tile_vertex_attribute(type, attribute, index, output);
    }
    auto const& cached = tile->intersect_mesh->checked_vertex(index);
    auto* const values = static_cast<std::uint8_t*>(output);
    if (attribute == 0) {
        ASSERT(type >= engine::MeshAttributeType::float1 && type <= engine::MeshAttributeType::float4);
        std::memset(output, 0, engine::mesh_attribute_float_count(type) * sizeof(float));
        return true;
    }
    if (static_cast<std::uint32_t>(attribute) <= 8) {
        ASSERT(type == engine::MeshAttributeType::packed_color);
        auto const level = cached.layer_levels[static_cast<std::size_t>(attribute - 1)];
        values[0] = level;
        values[1] = level;
        values[2] = level;
        values[3] = 1;
        return true;
    }
    if (static_cast<std::uint32_t>(attribute - 11) > 7) {
        return false;
    }
    ASSERT(type == engine::MeshAttributeType::packed_color);
    auto const level = cached.morph_layer_levels[static_cast<std::size_t>(attribute - 11)];
    values[0] = level;
    values[1] = level;
    values[2] = level;
    values[3] = 1;
    return true;
}

engine::FootStepMaterialMask TerrainTile::TileMesh::triangle_foot_step_material_mask(std::int32_t index) const {
    engine::FootStepMaterialMask mask;
    std::array<std::int32_t, 3> triangle;
    TileMesh::node_container()->triangle(index, triangle, nullptr);
    auto const& owner = *tile->terrain;
    std::int32_t layer = 0;
    if (tile->is_intersect_mode()) {
        auto const& vertices = tile->intersect_mesh->vertices;
        auto const first = vertices[static_cast<std::size_t>(triangle[0])].dominant_layer;
        auto const second = vertices[static_cast<std::size_t>(triangle[1])].dominant_layer;
        auto const third = vertices[static_cast<std::size_t>(triangle[2])].dominant_layer;
        layer = second == third ? second : first;
        ASSERT(static_cast<std::uint32_t>(layer) <= 7);
    } else {
        auto const tile_vertices = owner.tile_vertex_count * owner.tile_vertex_count;
        for (auto const vertex_index : triangle) {
            ASSERT(vertex_index >= 0 && tile_vertices > vertex_index);
        }
        auto const weights = [&](std::int32_t vertex_index) {
            auto const grid = tile->grid_index_of_tile_vertex(vertex_index);
            return owner.vertices[owner.vertex_count_z * grid.x + grid.z].layer_weights;
        };
        layer = dominant_layer_from_weights({weights(triangle[0]), weights(triangle[1]), weights(triangle[2])});
    }
    auto const* const sounds = owner.layer_foot_step_sounds(layer);
    if (sounds != nullptr) {
        mask.value = static_cast<std::int32_t>(static_cast<std::uint32_t>(sounds->material & 0xff) << 3);
    }
    return mask;
}

void TerrainTile::on_removed_from_octree(engine::Octree* octree) {
    engine::GameObject::on_removed_from_octree(octree);
    if (water_tile.id == 0) {
        return;
    }
    engine::release_occlusion_water_tile(water_tile.id);
    ASSERT(water_tile.id == 0);
}

void TerrainTile::release_resources() {
    ASSERT(terrain != nullptr);
    tile_mesh.reset();
    if (vertex_buffer != nullptr) {
        terrain->release_texture_entry(vertex_buffer, first_vertex, mesh_vertex_count);
    }
    if (water_tile.id != 0) {
        engine::release_occlusion_water_tile(water_tile.id);
        ASSERT(water_tile.id == 0);
    }
    vertex_input_layout.reset();
    if (shader_entry != nullptr) {
        terrain->release_shader_entry(shader_entry, shader);
    }
    terrain = nullptr;
}

float TerrainTile::detail_level(engine::ViewState const* view, float maximum_level, bool raised_minimum) const {
    auto const detail = std::max(primary_detail_error * 1.3333333f, secondary_detail_error * 0.8f);
    auto const bias = view->level_of_detail_distance_bias;
    auto const scale = view->level_of_detail_distance_scale;
    auto const distance = bias + scale * bounding_box.squared_distance_to(view->level_of_detail_position);
    float level = maximum_level;
    if (detail >= engine::small_magnitude_bound) {
        level = 0;
        if (distance > 0) {
            level = std::sqrt(std::sqrt(distance)) / std::min(detail, 8.0f);
        }
    }
    auto const limit = std::sqrt(std::sqrt(distance)) * 0.25f;
    level = level < limit ? level : limit;
    if (level > maximum_level) {
        return maximum_level;
    }
    if (raised_minimum) {
        return level < 1.0f ? 1.0f : level;
    }
    return level < 0.0f ? 0.0f : level;
}

namespace {
constexpr float MINIMUM_HALF_EXTENT = 0.01f;
}

engine::Vector3<float> TerrainTile::fit_point(std::int32_t row, std::int32_t column) const {
    auto const& owner = *terrain;
    auto const slot = owner.tile_vertex_indices[owner.tile_vertex_count * row + column];
    engine::Vertex vertex;
    tile_vertex(slot, vertex, true);
    return {.x = vertex.position.x, .y = vertex.position.z, .z = vertex.position.y};
}

void TerrainTile::fit_bounds(TerrainTileBands& bands, float& error, std::int32_t first_row, std::int32_t last_row, std::int32_t first_column,
                               std::int32_t last_column) const {
    TerrainPlaneFit fit;
    fit.reset();
    for (auto column = first_column; column <= last_column; ++column) {
        for (auto row = first_row; row <= last_row; ++row) {
            fit.add_point(fit_point(row, column));
        }
    }
    fit.solve();
    float upper_offset;
    float lower_offset;
    fit.plane.begin_range(upper_offset, lower_offset, error);
    for (auto column = first_column; column <= last_column; ++column) {
        for (auto row = first_row; row <= last_row; ++row) {
            fit.plane.extend_range(fit_point(row, column), upper_offset, lower_offset, error);
        }
    }
    std::array<engine::Vector3<float>, 4> const corners = {
        fit_point(first_row, first_column),
        fit_point(last_row, first_column),
        fit_point(last_row, last_column),
        fit_point(first_row, last_column),
    };
    bands.fill(corners.data(), fit.plane, upper_offset, lower_offset);
}

bool TerrainTile::handle_message(void* message) {
    auto* const query = static_cast<GetTerrainTileEntityMessage*>(message);
    if (query->type == engine::GameObjectMessageType::user_defined && query->identifier == terrain_tile_message_name()) {
        query->tile = this;
        return true;
    }
    return engine::GameObject::handle_message(message);
}

void TerrainTile::build_bounds(engine::JobState& job) {
    auto* const mesh = collision_geometry.get();
    engine::FilePath path;
    compute_secondary_detail_error();
    auto const& mesh_bounds = *mesh->bounds(job, path);
    auto const half_z = std::fmax(mesh_bounds.half_extents.z, MINIMUM_HALF_EXTENT);
    auto const center = mesh_bounds.center;
    auto const half_x = std::fmax(mesh_bounds.half_extents.x, MINIMUM_HALF_EXTENT);
    auto const half_y = std::fmax(mesh_bounds.half_extents.y, MINIMUM_HALF_EXTENT);
    flags = (flags & ~engine::bounds_state_flags) | engine::GameObjectFlag::renderable | engine::GameObjectFlag::world_changed;
    auto& local = local_bounding_box;
    local.center = center;
    local.half_extents = {.x = half_x, .y = half_y, .z = half_z};
    local.axes = {{
        {.x = 1.0f, .y = 0.0f, .z = 0.0f},
        {.x = 0.0f, .y = 1.0f, .z = 0.0f},
        {.x = 0.0f, .y = 0.0f, .z = 1.0f},
    }};
    update_hierarchy(true, false, 0);
    auto const side = terrain->tile_vertex_count;
    TerrainTileBands bands;
    bands.clear();
    fit_bounds(bands, primary_detail_error, 0, side - 1, 0, side - 1);
}

namespace {
constexpr std::uint8_t half_resolution_flag = 0x8;

constexpr std::uint8_t water_tile_flag = 0x4;

constexpr float WATER_WAVE_SCALE = 0.23f;
}

std::int32_t TerrainTile::tile_vertex_total() const {
    if (is_intersect_mode()) {
        auto const count = intersect_mesh->vertices.size();
        ASSERT(count < static_cast<std::size_t>(INT32_MAX));
        return static_cast<std::int32_t>(count);
    }
    return terrain_vertex_total();
}

std::int32_t TerrainTile::terrain_vertex_total() const {
    auto const side = terrain->tile_vertex_count;
    auto const full_count = side * side;
    auto const half_side = (side - 1) / 2 + 1;
    return (resolution_flags & half_resolution_flag) == 0 ? full_count : half_side * half_side;
}

void TerrainTile::on_inserted_into_octree(engine::Octree* octree) {
    engine::GameObject::on_inserted_into_octree(octree);
    if ((resolution_flags & water_tile_flag) == 0 || water_tile.id != 0) {
        return;
    }
    {
        auto created = engine::OcclusionWaterTile::create(water_box);
        std::swap(created.id, water_tile.id);
    }
    ASSERT(water_tile.id != 0);
}

void TerrainTile::update_water_tile(TileMesh const* mesh) {
    auto const water_level = terrain->water.wave_strength;
    auto const count = mesh->get_vertex_count();
    for (std::int32_t index = 0; index < count; ++index) {
        engine::Vector3<float> position;
        mesh->get_vertex_position(index, &position);
        if (position.y < water_level * WATER_WAVE_SCALE + 0.0f) {
            resolution_flags = static_cast<std::uint8_t>(resolution_flags | water_tile_flag);
            auto const previous_height = water_box.half_extents.y;
            water_box.half_extents.y = std::fmax(water_level * WATER_WAVE_SCALE, 0.01f);
            if (octree_node == nullptr) {
                return;
            }
            if (water_tile.id != 0) {
                if (water_box.half_extents.y != previous_height) {
                    water_tile.update(water_box);
                }
                return;
            }
            {
                auto created = engine::OcclusionWaterTile::create(water_box);
                std::swap(created.id, water_tile.id);
            }
            ASSERT(water_tile.id != 0);
            return;
        }
    }
    resolution_flags = static_cast<std::uint8_t>(resolution_flags & ~water_tile_flag);
    if (water_tile.id != 0) {
        engine::release_occlusion_water_tile(water_tile.id);
        ASSERT(water_tile.id == 0);
    }
}

void TerrainTile::build_mesh_buffers() {
    auto* const mesh = static_cast<TileMesh*>(collision_geometry.get());
    ASSERT(mesh != nullptr);
    engine::RendererContextAcquisition acquisition(engine::Renderer::instance());
    auto* const context = acquisition.lock.context;
    mesh_vertex_count = tile_vertex_total();
    engine::VertexBufferWriter writer;
    if (vertex_buffer != nullptr) {
        writer = vertex_buffer->reopen_writer(context, false);
    } else {
        TerrainVertexAllocation allocation;
        auto const half_resolution = ((resolution_flags >> 3) & 1) != 0;
        writer = terrain->allocate_tile_vertices(context, &shader, half_resolution, is_intersect_mode(), mesh_vertex_count, &allocation, &first_vertex);
        vertex_buffer = allocation.buffer;
        vertex_input_option = allocation.option;
        if (mesh_vertex_count == 0 || is_intersect_mode()) {
            index_offset = -1;
        } else if (vertex_input_option != 0) {
            index_offset = 0;
        } else {
            auto const quotient = first_vertex / mesh_vertex_count;
            if ((resolution_flags & half_resolution_flag) != 0) {
                index_offset = (detail_level_count * 16 - 16) * quotient;
            } else {
                index_offset = (quotient * detail_level_count) * 16;
            }
        }
    }
    update_water_tile(mesh);
    {
        engine::VertexConversionScratch scratch;
        auto const count = mesh_vertex_count;
        if (count >= 1) {
            auto const* const vertex_elements = &shader->setup.vertex_elements;
            for (std::int32_t index = 0; index != count; ++index) {
                vertex_elements->write_vertex_attributes(mesh, &scratch, &writer, index,
                                              first_vertex + index, nullptr, nullptr, nullptr, 0);
            }
        }
    }
    vertex_buffer->commit_vertices(context, &writer);
    vertex_input_layout = shader->find_or_create_vertex_input_layout(vertex_buffer, vertex_input_option);
}

namespace {
constexpr std::uint32_t CHANNEL_BIT_COUNT = 4;

constexpr std::uint32_t CHANNEL_MASK = 0xf;

std::int32_t weight_level(std::uint32_t weights, std::uint32_t channel) {
    auto const shift = (channel * CHANNEL_BIT_COUNT) & 31;
    auto const scaled = static_cast<float>((weights >> shift) & CHANNEL_MASK) * 17.0f;
    auto const rounding = scaled < 0 ? -0.49999988f : 0.5f;
    return static_cast<std::uint8_t>(static_cast<std::int32_t>(scaled + rounding));
}

std::int32_t level_difference(std::vector<TerrainVertex> const& vertices, std::int64_t first, std::int64_t second, std::uint32_t channel) {
    auto const first_level = weight_level(vertices[first].layer_weights, channel);
    auto const second_level = weight_level(vertices[second].layer_weights, channel);
    return std::abs(first_level - second_level);
}

constexpr std::size_t MAXIMUM_LAYER_CHANNELS = 8;
}

void TerrainTile::assign_layer_channels() {
    auto const& owner = *terrain;
    std::array<bool, MAXIMUM_LAYER_CHANNELS> present = {};
    auto const side = static_cast<std::int64_t>(owner.tile_vertex_count);
    auto const stride = static_cast<std::int64_t>(owner.vertex_count_z);
    for (std::int64_t x = 0; x < side; ++x) {
        for (std::int64_t z = 0; z < side; ++z) {
            auto const weights = owner.vertices[(x + origin_x) * stride + z + origin_z].layer_weights;
            for (std::uint32_t layer = 0; layer != MAXIMUM_LAYER_CHANNELS; ++layer) {
                if (((weights >> (layer * CHANNEL_BIT_COUNT)) & CHANNEL_MASK) != 0) {
                    present[layer] = true;
                }
            }
        }
    }
    layer_channels.fill(-1);
    layer_channel_count = 0;
    std::int32_t count = 0;
    for (auto const layer_present : present) {
        if (layer_present) {
            ++count;
            layer_channel_count = static_cast<std::uint8_t>(count);
        }
    }
    ASSERT(owner.layer_count < 9);
    if (owner.layer_count < count) {
        layer_channel_count = static_cast<std::uint8_t>(owner.layer_count);
        ASSERT(false);
    }
    if (present[0]) {
        layer_channels[0] = 0;
    }
    for (std::uint32_t layer = 1; layer != MAXIMUM_LAYER_CHANNELS; ++layer) {
        if (!present[layer]) {
            continue;
        }
        auto const preferred = layer % layer_channel_count;
        if (layer_channels[preferred] == -1) {
            layer_channels[preferred] = static_cast<std::int8_t>(layer);
            continue;
        }
        for (std::uint32_t slot = 0; slot != layer_channel_count; ++slot) {
            if (layer_channels[slot] == -1) {
                layer_channels[slot] = static_cast<std::int8_t>(layer);
                break;
            }
        }
    }
    if (layer_channel_count >= MAXIMUM_LAYER_CHANNELS) {
        return;
    }
    std::uint32_t layer = 0;
    for (std::size_t slot = layer_channel_count; slot != MAXIMUM_LAYER_CHANNELS; ++slot) {
        while (layer != MAXIMUM_LAYER_CHANNELS && present[layer]) {
            ++layer;
        }
        if (layer == MAXIMUM_LAYER_CHANNELS) {
            return;
        }
        layer_channels[slot] = static_cast<std::int8_t>(layer);
        ++layer;
    }
}

void TerrainTile::compute_secondary_detail_error() {
    float maximum = 0.0f;
    auto const& owner = *terrain;
    auto const size = owner.tile_vertex_count;
    for (std::uint32_t channel = 0; channel != layer_channel_count; ++channel) {
        if (size <= 1) {
            continue;
        }
        auto const stride = static_cast<std::int64_t>(owner.vertex_count_z);
        auto const base = static_cast<std::int64_t>(origin_x) * stride + origin_z;
        std::int32_t sum = 0;
        for (std::int64_t row = 0; row != size; ++row) {
            for (std::int64_t column = 1; column != size; ++column) {
                auto const second = base + column * stride + row;
                sum += level_difference(owner.vertices, second, second - stride, channel);
            }
        }
        for (std::int64_t row = 0; row != size; ++row) {
            for (std::int64_t column = 1; column != size; ++column) {
                auto const second = base + row * stride + column;
                sum += level_difference(owner.vertices, second, second - 1, channel);
            }
        }
        auto const pair_count = 2 * ((size - 1) * (size - 1) + size) - 2;
        auto const average = static_cast<float>(sum) / static_cast<float>(pair_count);
        maximum = average > maximum ? average : maximum;
    }
    secondary_detail_error = maximum / 15.0f;
}

std::size_t TerrainTile::carved_triangle_count() const {
    auto const* const mesh = static_cast<TileMesh const*>(collision_geometry.get());
    return mesh->node_container()->triangle_count();
}

void TerrainTile::carved_triangle(std::int32_t index, std::array<std::int32_t, 3>& vertices) const {
    auto const* const mesh = static_cast<TileMesh const*>(collision_geometry.get());
    mesh->node_container()->triangle(index, vertices, nullptr);
}

void TerrainTile::carved_vertex(std::int32_t index, engine::Vertex& vertex) const {
    static_cast<TileMesh const*>(collision_geometry.get())->get_vertex(index, &vertex);
}

namespace {
using engine::Plane;
}

std::uint8_t TerrainTile::blended_level(float first_weight, std::uint8_t first, float second_weight, std::uint8_t second, float third_weight,
                                         std::uint8_t third) {
    auto const blended = first_weight * static_cast<float>(first) + second_weight * static_cast<float>(second) +
                         third_weight * static_cast<float>(third);
    if (!(blended > 0.0f)) {
        return 0;
    }
    if (!(blended < 255.0f)) {
        return 0xff;
    }
    return static_cast<std::uint8_t>(static_cast<std::int32_t>(blended + 0.5f));
}

float TerrainTile::blended_channel(float first_weight, std::uint32_t first, float second_weight, std::uint32_t second, float third_weight,
                                     std::uint32_t third, std::uint32_t shift) {
    auto const first_level = static_cast<float>((first >> shift) & 0xffU);
    auto const second_level = static_cast<float>((second >> shift) & 0xffU);
    auto const third_level = static_cast<float>((third >> shift) & 0xffU);
    return (first_weight * first_level + second_weight * second_level + third_weight * third_level) * 0.003921569f;
}

namespace {
std::int32_t remapped_index(std::uint32_t index, engine::StandardFace const& face, std::int32_t first_new_index) {
    ASSERT(index <= 4);
    if (index == 3) {
        return first_new_index;
    }
    if (index == 4) {
        return first_new_index + 1;
    }
    return face.vertices[index];
}
}

TerrainTile::TileMeshVertex const& TerrainTile::checked_vertex(std::vector<TileMeshVertex> const& mesh_vertices, std::int64_t index) {
    auto const count = mesh_vertices.size();
    auto const position = static_cast<std::size_t>(index);
    ASSERT_VECTOR_INDEX(position, count);
    return mesh_vertices[position];
}

namespace {
struct CutFacePieces {
    std::array<engine::StandardFace, 3> faces;
    std::array<TerrainTile::TileMeshVertex, 2> vertices;
    std::int32_t vertex_count = 0;
    std::int32_t first_count = 0;
    std::int32_t second_count = 0;
};
}

bool TerrainTile::is_behind_every_plane(TunnelConvexIntersector const& intersector, std::vector<TileMeshVertex> const& mesh_vertices,
                                          engine::StandardFace const& face) {
    auto const count = mesh_vertices.size();
    auto const first_index = static_cast<std::size_t>(static_cast<std::int64_t>(face.vertices[0]));
    ASSERT_VECTOR_INDEX(first_index, count);
    auto const second_index = static_cast<std::size_t>(static_cast<std::int64_t>(face.vertices[1]));
    ASSERT_VECTOR_INDEX(second_index, count);
    auto const third_index = static_cast<std::size_t>(static_cast<std::int64_t>(face.vertices[2]));
    ASSERT_VECTOR_INDEX(third_index, count);
    auto const& first = mesh_vertices[first_index].vertex.position;
    auto const& second = mesh_vertices[second_index].vertex.position;
    auto const& third = mesh_vertices[third_index].vertex.position;
    for (auto const& plane : intersector.planes) {
        auto const first_distance = engine::plane_distance(plane, first);
        auto const second_distance = engine::plane_distance(plane, second);
        auto const third_distance = engine::plane_distance(plane, third);
        auto const front_count = (first_distance >= 0.0f ? 1 : 0) + (second_distance >= 0.0f ? 1 : 0);
        auto const third_front = third_distance >= 0.0f ? -1 : 0;
        if (front_count != third_front) {
            return false;
        }
    }
    return true;
}

std::int32_t TerrainTile::classify_face_against_tunnel(TunnelConvexIntersector const& intersector, engine::StandardFace const& face,
                                                         std::vector<TileMeshVertex> const& mesh_vertices) {
    auto const* const base = mesh_vertices.data();
    auto const first = base[static_cast<std::int64_t>(face.vertices[0])].vertex.position;
    auto const second = base[static_cast<std::int64_t>(face.vertices[1])].vertex.position;
    auto const third = base[static_cast<std::int64_t>(face.vertices[2])].vertex.position;
    std::array<Plane<float>, 5> face_planes;
    face_planes[0].set_from_points(first, second, third, true);
    face_planes[1].set_from_points(third, second, first, true);
    face_planes[2].set_from_points(face_planes[0].normal + first, first, second, true);
    face_planes[3].set_from_points(face_planes[0].normal + second, second, third, true);
    face_planes[4].set_from_points(face_planes[0].normal + third, third, first, true);
    if (intersector.vertices.empty()) {
        return 1;
    }
    for (auto const& face_plane : face_planes) {
        auto all_outside = true;
        for (auto const& vertex : intersector.vertices) {
            if (engine::plane_distance(face_plane, vertex) <= 0.0f) {
                all_outside = false;
                break;
            }
        }
        if (all_outside) {
            return 1;
        }
    }
    auto inside = true;
    for (auto const& plane : intersector.planes) {
        auto const first_distance = engine::plane_distance(plane, first);
        auto const second_distance = engine::plane_distance(plane, second);
        auto const third_distance = engine::plane_distance(plane, third);
        auto const count =(second_distance > 0.0f ? 1 : 0) + (first_distance > 0.0f ? 1 : 0) + (third_distance > 0.0f ? 1 : 0);
        if (count == 0) {
            continue;
        }
        if (count == 3) {
            return 1;
        }
        inside = false;
    }
    return inside ? 2 : 0;
}

void TerrainTile::split_face_by_plane(engine::StandardFace const& face, Plane<float> const& plane, std::vector<TileMeshVertex> const& vertices,
                                        std::int32_t first_new_index, TileMeshVertex* new_vertices, std::int32_t* new_vertex_count,
                                        engine::StandardFace* new_faces, std::int32_t* first_face_count,
                                        std::int32_t* second_face_count) const {
    auto const& first = checked_vertex(vertices, face.vertices[0]);
    auto const& second = checked_vertex(vertices, face.vertices[1]);
    auto const& third = checked_vertex(vertices, face.vertices[2]);
    engine::TriangleSplit split;
    split.split_triangle_by_plane(first.vertex.position, second.vertex.position, third.vertex.position, plane);
    *first_face_count = split.first_face_count;
    *second_face_count = split.second_face_count;
    *new_vertex_count = split.new_vertex_count;
    if (split.new_vertex_count >= 1) {
        auto const* weights = split.weights.data();
        auto* output = new_vertices;
        do {
            auto const first_weight = (*weights)[0];
            auto const second_weight = (*weights)[1];
            auto const third_weight = (*weights)[2];
            auto& vertex = output->vertex;
            vertex.position.x = first.vertex.position.x * first_weight + second.vertex.position.x * second_weight +
                                third.vertex.position.x * third_weight;
            vertex.position.y = first.vertex.position.y * first_weight + second.vertex.position.y * second_weight +
                                third.vertex.position.y * third_weight;
            vertex.position.z = first_weight * first.vertex.position.z + second_weight * second.vertex.position.z +
                                third_weight * third.vertex.position.z;
            auto normal_x = first.vertex.normal.x * first_weight + second.vertex.normal.x * second_weight + third.vertex.normal.x * third_weight;
            auto normal_y = first.vertex.normal.y * first_weight + second.vertex.normal.y * second_weight + third.vertex.normal.y * third_weight;
            auto normal_z = first_weight * first.vertex.normal.z + second_weight * second.vertex.normal.z + third_weight * third.vertex.normal.z;
            auto const length = std::sqrt(normal_x * normal_x + normal_y * normal_y + normal_z * normal_z);
            if (length < 0x1p-22f) {
                normal_x = 0.0f;
                normal_y = 0.0f;
                normal_z = 0.0f;
            } else {
                auto const inverse = 1.0f / length;
                normal_x = normal_x * inverse;
                normal_y = normal_y * inverse;
                normal_z = normal_z * inverse;
            }
            vertex.normal = {.x = normal_x, .y = normal_y, .z = normal_z};
            for (std::size_t coordinate = 0; coordinate != 2; ++coordinate) {
                auto const& first_coordinates = first.vertex.texture_coordinates[coordinate];
                auto const& second_coordinates = second.vertex.texture_coordinates[coordinate];
                auto const& third_coordinates = third.vertex.texture_coordinates[coordinate];
                vertex.texture_coordinates[coordinate] = {
                    .x = first_coordinates.x * first_weight + second_coordinates.x * second_weight + third_coordinates.x * third_weight,
                    .y = first_coordinates.y * first_weight + second_coordinates.y * second_weight + third_coordinates.y * third_weight,
                };
            }
            engine::PackedColor color;
            color.set_red_fraction(blended_channel(first_weight, first.vertex.color, second_weight, second.vertex.color, third_weight,
                                                   third.vertex.color, 0));
            color.set_green_fraction(blended_channel(first_weight, first.vertex.color, second_weight, second.vertex.color, third_weight,
                                                     third.vertex.color, 8));
            color.set_blue_fraction(blended_channel(first_weight, first.vertex.color, second_weight, second.vertex.color, third_weight,
                                                    third.vertex.color, 16));
            color.set_alpha_fraction(blended_channel(first_weight, first.vertex.color, second_weight, second.vertex.color, third_weight,
                                                     third.vertex.color, 24));
            vertex.color = color.channels;
            for (std::size_t level = 0; level != 8; ++level) {
                output->layer_levels[level] = blended_level(first_weight, first.layer_levels[level], second_weight, second.layer_levels[level],
                                                            third_weight, third.layer_levels[level]);
                output->morph_layer_levels[level] =
                    blended_level(first_weight, first.morph_layer_levels[level], second_weight, second.morph_layer_levels[level],
                                  third_weight, third.morph_layer_levels[level]);
            }
            output->dominant_layer = terrain->dominant_layer_at(vertex.position.x, vertex.position.z);
            ++output;
            ++weights;
        } while (output - new_vertices < *new_vertex_count);
    }
    auto const face_count = *first_face_count + *second_face_count;
    auto const* source = split.faces.data();
    auto* destination = new_faces;
    for (std::int32_t remaining = face_count; remaining > 0; --remaining) {
        destination->vertices = source->vertices;
        destination->material = face.material;
        for (auto& vertex_index : destination->vertices) {
            vertex_index = remapped_index(static_cast<std::uint32_t>(vertex_index), face, first_new_index);
        }
        ++destination;
        ++source;
    }
}

bool TerrainTile::cut_face_by_tunnels(std::size_t face_index, RefObjectList const& tunnels) {
    ASSERT(is_intersect_mode());
    auto& faces = intersect_mesh->face_list.faces;
    auto& vertices = intersect_mesh->vertices;
    auto* const face = faces.data() + face_index;
    auto const intersector_count = static_cast<std::int32_t>(tunnels.size());
    if (intersector_count < 1) {
        return false;
    }
    std::vector<TunnelConvexIntersector*> overlapping;
    for (std::int32_t index = 0; index != intersector_count; ++index) {
        auto* const intersector = static_cast<TunnelConvexIntersector*>(tunnels.at(index));
        auto const overlap = classify_face_against_tunnel(*intersector, *face, vertices);
        if (overlap == 1) {
            continue;
        }
        if (overlap == 2) {
            faces.erase(faces.begin() + static_cast<std::ptrdiff_t>(face_index));
            return true;
        }
        overlapping.push_back(intersector);
    }
    if (overlapping.empty()) {
        return false;
    }
    std::vector<engine::StandardFace> pending;
    std::vector<engine::StandardFace> front;
    std::vector<engine::StandardFace> outside;
    pending.push_back(*face);
    faces.erase(faces.begin() + static_cast<std::ptrdiff_t>(face_index));
    for (std::size_t intersector_index = 0; intersector_index != overlapping.size(); ++intersector_index) {
        auto const& intersector = *overlapping[intersector_index];
        for (auto const& plane : intersector.planes) {
            for (auto remaining = pending.size(); remaining != 0; --remaining) {
                CutFacePieces pieces;
                auto* const current = pending.data() + (remaining - 1);
                auto touched = false;
                for (auto* other : overlapping) {
                    if (classify_face_against_tunnel(*other, *current, vertices) != 1) {
                        touched = true;
                        break;
                    }
                }
                if (!touched) {
                    outside.push_back(*current);
                    pending.erase(pending.begin() + static_cast<std::ptrdiff_t>(remaining - 1));
                    continue;
                }
                split_face_by_plane(*current, plane, vertices, static_cast<std::int32_t>(vertices.size()), pieces.vertices.data(),
                                    &pieces.vertex_count, pieces.faces.data(), &pieces.first_count, &pieces.second_count);
                if (pieces.first_count != 0 && pieces.second_count == 0) {
                    front.push_back(*current);
                    pending.erase(pending.begin() + static_cast<std::ptrdiff_t>(remaining - 1));
                } else if (pieces.first_count != 0) {
                    for (std::int32_t vertex = 0; vertex < pieces.vertex_count; ++vertex) {
                        vertices.push_back(pieces.vertices[static_cast<std::size_t>(vertex)]);
                    }
                    for (std::int32_t piece = 0; piece < pieces.first_count; ++piece) {
                        front.push_back(pieces.faces[static_cast<std::size_t>(piece)]);
                    }
                    pending.erase(pending.begin() + static_cast<std::ptrdiff_t>(remaining - 1));
                    for (std::int32_t piece = 0; piece < pieces.second_count; ++piece) {
                        auto const& candidate = pieces.faces[static_cast<std::size_t>(pieces.first_count + piece)];
                        auto contained = false;
                        for (auto* other : overlapping) {
                            if (other->planes.empty() || is_behind_every_plane(*other, vertices, candidate)) {
                                contained = true;
                                break;
                            }
                        }
                        if (!contained) {
                            pending.push_back(candidate);
                        }
                    }
                }
            }
        }
        if (intersector_index + 1 < overlapping.size()) {
            std::swap(pending, front);
            front.clear();
        }
    }
    faces.reserve(faces.size() + front.size() + outside.size());
    faces.insert(faces.end(), front.begin(), front.end());
    faces.insert(faces.end(), outside.begin(), outside.end());
    return true;
}

namespace {
constexpr std::uint8_t tile_pending_flag = 0x8;

constexpr std::uint32_t TILE_RENDER_LAYERS = 1;
}

TerrainTile::TerrainTile(Terrain& owner, TerrainGridIndex const& origin, std::int32_t level_count, std::int32_t pending_flag)
    : engine::GameObject(engine::GameObjectFlag{}), terrain(&owner), detail_level_count(level_count), origin_x(origin.x), origin_z(origin.z), layer_channels{0, 1, 2, 3, 4, 5, 6, 7},
      layer_channel_count(1), resolution_flags(pending_flag != 0 ? tile_pending_flag : 0), detail_levels_applied(true) {
    if (requested_render_layers != TILE_RENDER_LAYERS) {
        set_render_layers(TILE_RENDER_LAYERS);
    }
    auto const spacing = owner.vertex_spacing;
    auto const half_spacing = spacing * 0.5;
    auto const tile_extent = static_cast<float>(half_spacing * static_cast<double>(owner.tile_size));
    water_box.half_extents.x = tile_extent;
    water_box.half_extents.y = 0.23f;
    water_box.half_extents.z = tile_extent;
    auto const extent_double = static_cast<double>(tile_extent);
    auto const shifted_x = static_cast<double>(origin_x) * spacing + extent_double;
    auto const span_x = tile_extent * static_cast<float>(owner.tile_count_x);
    water_box.center.x = static_cast<float>(shifted_x - static_cast<double>(span_x));
    water_box.center.y = 0;
    auto const negated_origin_z = static_cast<double>(-origin_z);
    auto const shifted_z = negated_origin_z * spacing - extent_double;
    auto const span_z = tile_extent * static_cast<float>(owner.tile_count_z);
    water_box.center.z = static_cast<float>(shifted_z + static_cast<double>(span_z));
}

namespace {
constexpr engine::TextureFlag color_texture_flags = engine::TextureFlag::srgb | engine::TextureFlag::srgb_scaling | engine::TextureFlag::mipmaps;

constexpr engine::TextureFlag blended_texture_flags = engine::TextureFlag::no_compress | engine::TextureFlag::mipmaps;

constexpr engine::TextureLoadOptions COMBINED_TEXTURE_OPTIONS = {.values = {2, 0, 0, 3, 0, 0, 4, 0, 0, 6, 1, 0}};

constexpr engine::TextureLoadOptions BUMP_WITHOUT_HEIGHT_OPTIONS = {.values = {2, 0, 0, 3, 0, 0, 4, 0, 0, 0, 0, 0}};
}

void TerrainTile::build_material(engine::JobState& job) {
    auto const layer_count = layer_channel_count;
    auto& owner = *terrain;
    std::vector<std::shared_ptr<engine::Texture>> textures;
    std::vector<engine::Vector4<float>> layer_vectors;
    if (map_index == -1) {
        textures.emplace_back();
    } else {
        std::shared_ptr<engine::Texture> map_texture;
        auto const& maps = owner.map_entries;
        if (map_index >= 0 && maps.size() > static_cast<std::size_t>(map_index)) {
            map_texture = maps[static_cast<std::size_t>(map_index)].texture->texture;
        }
        textures.push_back(map_texture);
    }
    auto& job_content = job.content();
    auto const saved_warning_flag = job_content.errors_as_warnings;
    job_content.errors_as_warnings = true;
    for (std::size_t channel = 0; channel != layer_count; ++channel) {
        auto const& layer = owner.texture_layers[static_cast<std::size_t>(static_cast<std::int8_t>(layer_channels[channel]))];
        auto const& repeats = layer.texture_repeats;
        auto const has_base = !layer.textures[0].text.empty();
        auto const has_detail = !layer.textures[1].text.empty();
        auto const mask_and_fade = layer.detail_mode == TerrainLayerDetailMode::mask_and_fade;
        std::shared_ptr<engine::Texture> base;
        std::shared_ptr<engine::Texture> detail;
        std::shared_ptr<engine::Texture> bump;
        engine::Vector4<float> layer_repeats = {};
        engine::Vector4<float> detail_mask = {};
        if (!has_base && !has_detail) {
            base = engine::white_texture();
        } else if (!has_base) {
            auto flags = color_texture_flags;
            base = engine::load_texture(job, layer.textures[1], engine::PixelFormat::dxt1, &flags, nullptr);
            layer_repeats.x = repeats[1];
        } else {
            if (has_detail && mask_and_fade && !layer.detail_mask_texture.text.empty()) {
                std::array<engine::CombinedTextureSource, 2> sources;
                sources[0].path = layer.textures[0];
                sources[1].path = layer.detail_mask_texture;
                auto flags = color_texture_flags | blended_texture_flags;
                base = engine::load_combined_texture(job, 2, sources.data(), engine::PixelFormat::rgba8, &flags, &COMBINED_TEXTURE_OPTIONS);
            } else {
                auto flags = color_texture_flags;
                base = engine::load_texture(job, layer.textures[0], engine::PixelFormat::dxt1, &flags, nullptr);
            }
            layer_repeats.x = repeats[0];
            if (has_detail) {
                auto flags = color_texture_flags;
                detail = engine::load_texture(job, layer.textures[1], engine::PixelFormat::dxt1, &flags, nullptr);
                layer_repeats.y = repeats[1] > 0.0f ? repeats[1] : repeats[0];
                if (mask_and_fade) {
                    detail_mask = {.x = 1.0f,
                                   .y = layer.detail_fade_start,
                                   .z = layer.detail_fade_end,
                                   .w = layer.detail_mask_repeats > 0.0f ? layer.detail_mask_repeats : repeats[0]};
                }
            }
        }
        if (!layer.textures[2].text.empty()) {
            auto flags = blended_texture_flags;
            auto const has_height = !layer.textures[3].text.empty();
            if (layer.height_map_enabled && has_height) {
                bump = engine::load_modulated_texture(job, layer.textures[2], true, &flags, &layer.textures[3], false, false, layer.height_map_scale);
            } else if (layer.height_map_enabled) {
                bump = engine::load_bump_texture(job, layer.textures[2], engine::BumpTextureOption::scaled | engine::BumpTextureOption::transparent_alpha,
                                                 engine::PixelFormat::rgba8, &flags, layer.height_map_scale);
            } else {
                std::array<engine::CombinedTextureSource, 2> sources;
                sources[0].path = layer.textures[2];
                if (has_height) {
                    sources[1].path = layer.textures[3];
                }
                auto const* const options = has_height ? &COMBINED_TEXTURE_OPTIONS : &BUMP_WITHOUT_HEIGHT_OPTIONS;
                bump = engine::load_combined_texture(job, 1, sources.data(), engine::PixelFormat::rgba8, &flags, options);
            }
            layer_repeats.z = repeats[2] > 0.0f ? repeats[2] : repeats[0];
        }
        textures.push_back(std::move(base));
        textures.push_back(std::move(detail));
        textures.push_back(std::move(bump));
        layer_vectors.push_back(layer_repeats);
        layer_vectors.push_back(detail_mask);
    }
    job_content.errors_as_warnings = saved_warning_flag;
    vertex_input_layout.reset();
    auto built = terrain->build_shader(job, textures, layer_vectors);
    if (shader_entry != nullptr) {
        if (shader_entry != built && tile_mesh != nullptr) {
            static_cast<engine::MeshBase*>(tile_mesh.get())->invalidate(engine::MeshInvalidationFlag::materials);
        }
        terrain->release_shader_entry(shader_entry, shader);
    }
    shader = built->shader;
    shader_entry = std::move(built);
}

namespace {
constexpr std::uint8_t BUILD_CLEAR_MASK = 0xfc;
}

TerrainTile::IntersectFaceList::~IntersectFaceList() = default;

TerrainTile::TileMesh::TileMesh(TerrainTile const* owner) : tile(owner) {}

void TerrainTile::build(engine::JobState& job) {
    auto step = job.begin_progress_step(10);
    step.set(1, nullptr);
    build_material(job);
    step.set(4, nullptr);
    tile_mesh.reset(new TerrainTile::TileMesh(this));
    auto* const current = tile_mesh.get();
    current->invalidate(engine::MeshInvalidationFlag::geometry | engine::MeshInvalidationFlag::materials);
    set_mesh(current);
    build_mesh_buffers();
    step.set(5, nullptr);
    build_bounds(job);
    resolution_flags = static_cast<std::uint8_t>(resolution_flags & BUILD_CLEAR_MASK);
}

void TerrainTile::rebuild_vertex_buffers(engine::JobState& job, bool rebuild_material) {
    std::shared_ptr<engine::Shader> previous_shader = shader;
    engine::RendererContextAcquisition acquisition(engine::Renderer::instance());
    auto* const context = acquisition.lock.context;
    if (rebuild_material) {
        build_material(job);
    }
    auto* const mesh = static_cast<TileMesh*>(collision_geometry.get());
    ASSERT(mesh != nullptr);
    auto const count = tile_vertex_total();
    engine::VertexBufferWriter writer;
    auto const& current_format = shader->setup.vertex_format;
    auto const& previous_format = previous_shader->setup.vertex_format;
    if (current_format.equals(previous_format) && count == mesh_vertex_count) {
        writer = vertex_buffer->reopen_writer(context, false);
    } else {
        vertex_input_layout.reset();
        terrain->release_texture_entry(vertex_buffer, first_vertex, mesh_vertex_count);
        mesh_vertex_count = count;
        TerrainVertexAllocation allocation;
        auto const half_resolution = ((resolution_flags >> 3) & 1) != 0;
        writer = terrain->allocate_tile_vertices(context, &shader, half_resolution, is_intersect_mode(), count, &allocation, &first_vertex);
        vertex_buffer = allocation.buffer;
        vertex_input_option = allocation.option;
        if (mesh_vertex_count == 0 || is_intersect_mode()) {
            index_offset = -1;
        } else if (allocation.option != 0) {
            index_offset = 0;
        } else {
            auto const quotient = first_vertex / mesh_vertex_count;
            if ((resolution_flags & half_resolution_flag) == 0) {
                index_offset = (quotient * detail_level_count) * 16;
            } else {
                index_offset = (detail_level_count * 16 - 16) * quotient;
            }
        }
    }
    update_water_tile(mesh);
    {
        engine::VertexConversionScratch scratch;
        auto const vertex_total = mesh_vertex_count;
        if (vertex_total >= 1) {
            auto const* const vertex_elements = &shader->setup.vertex_elements;
            for (std::int32_t index = 0; index != vertex_total; ++index) {
                vertex_elements->write_vertex_attributes(mesh, &scratch, &writer, index,
                                              first_vertex + index, nullptr, nullptr, nullptr, 0);
            }
        }
    }
    vertex_buffer->commit_vertices(context, &writer);
    if (vertex_input_layout == nullptr) {
        vertex_input_layout = shader->find_or_create_vertex_input_layout(vertex_buffer, vertex_input_option);
    }
    previous_shader.reset();
    build_bounds(job);
    if (is_intersect_mode()) {
        rebuild_intersect_indices();
        build_occupancy_mask();
    }
}

namespace {
constexpr std::uint32_t ENTITY_PARAMETER_COUNT = 3;

constexpr std::size_t NEIGHBOR_COUNT = 4;
}

void TerrainTile::render(engine::ViewState const*, std::int32_t) {
    auto* const layout = vertex_input_layout.get();
    if (layout == nullptr || rendered_park == nullptr) {
        return;
    }
    engine::set_current_render_object(this);
    auto const level = detail_levels[0];
    auto const level_index = static_cast<std::int32_t>(level);
    if (level < 0.0f || !(level <= static_cast<float>(detail_level_count - 1)) || level_index < 0 || detail_level_count <= level_index) {
        std::array<char, 0x100> message;
        std::snprintf(message.data(), message.size(), "Invalid detail level: %d (0x%X)", level_index, std::bit_cast<std::uint32_t>(level));
        engine::Tools::intern_error(message.data());
    }
    auto const floor_level = static_cast<float>(level_index);
    auto const fraction = level - floor_level;
    auto const parameters = engine::take_entity_parameters(ENTITY_PARAMETER_COUNT);
    auto& values = parameters->values;
    values[0].x = fraction;
    values[0].y = 0.0f;
    values[0].z = 0.0f;
    values[0].w = 0.0f;
    values[1].x = 0.0f;
    values[1].y = 0.0f;
    values[1].z = 1.0f;
    values[1].w = static_cast<float>(level_index * 5) - 0.5f;
    values[2] = {.x = map_world_scale.x, .y = map_world_scale.y, .z = map_world_offset.x, .w = map_world_offset.y};
    std::array<float*, NEIGHBOR_COUNT> const destinations = {&values[0].y, &values[0].z, &values[1].x, &values[1].y};
    std::int32_t neighbor_flags = 0;
    for (std::size_t neighbor_index = 0; neighbor_index != NEIGHBOR_COUNT; ++neighbor_index) {
        auto const neighbor = detail_levels[neighbor_index + 1];
        auto const neighbor_level = static_cast<std::int32_t>(neighbor);
        if (neighbor_level > level_index) {
            neighbor_flags |= 1 << neighbor_index;
        }
        if (neighbor_level != level_index || detail_level_count - 1 <= level_index) {
            continue;
        }
        auto const adjusted = neighbor - floor_level;
        auto const difference = adjusted > fraction ? fraction - adjusted : adjusted - fraction;
        auto const minimum = adjusted > fraction ? fraction : adjusted;
        *destinations[neighbor_index] = minimum / (difference + 1.0f);
    }
    detail_levels_applied = false;
    engine::IndexSlice const* slice = nullptr;
    if (is_intersect_mode()) {
        slice = &intersect_mesh->index_slice;
    } else {
        auto list_index = static_cast<std::int32_t>(static_cast<std::uint32_t>(neighbor_flags) |
                                                    ((static_cast<std::uint32_t>(level_index) & 0x0fffffffu) << 4));
        engine::IndexSlice const* base = nullptr;
        if ((resolution_flags & half_resolution_flag) != 0) {
            list_index -= 16;
            ASSERT(list_index >= 0 && list_index < ((detail_level_count << 4) - 16));
            base = terrain->half_mesh_slices.data();
        } else {
            ASSERT(list_index >= 0 && list_index < (detail_level_count << 4));
            base = terrain->full_mesh_slices.data();
        }
        slice = base + (index_offset + list_index);
    }
    engine::submit_index_slice(layout, slice, parameters.get(), 0);
    engine::current_render_objects[1] = nullptr;
}

namespace {
constexpr std::int32_t LAST_VALID_VERTEX_INDEX = 0xfffe;

constexpr std::int32_t OCCUPANCY_WIDTH = 0x80;

using engine::Vector3;
}

void TerrainTile::compact_intersect_vertices() {
    ASSERT(is_intersect_mode());
    auto& faces = intersect_mesh->face_list.faces;
    auto& vertices = intersect_mesh->vertices;
    auto const vertex_count = vertices.size();
    std::vector<std::uint8_t> used;
    if (vertex_count != 0) {
        used.assign(vertex_count, 0);
    }
    for (auto const& face : faces) {
        for (auto const index : face.vertices) {
            auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
            ASSERT(vertex_count > position);
            used[position] = 1;
        }
    }
    std::vector<std::int32_t> remap;
    if (vertex_count != 0) {
        remap.resize(vertex_count);
    }
    if (!vertices.empty()) {
        std::int32_t next = 0;
        for (std::size_t index = 0; index != vertex_count; ++index) {
            auto const kept = used[index] != 0;
            remap[index] = kept ? next : -1;
            if (kept) {
                ++next;
            }
        }
        for (auto index = static_cast<std::int64_t>(vertex_count) - 1; index != -1; --index) {
            if (used[static_cast<std::size_t>(index)] != 0) {
                continue;
            }
            vertices.erase(vertices.begin() + index);
        }
    }
    auto const new_vertex_count = vertices.size();
    for (auto& face : faces) {
        for (auto& index : face.vertices) {
            auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
            ASSERT(vertex_count > position);
            auto const mapped = remap[position];
            ASSERT(new_vertex_count > static_cast<std::size_t>(static_cast<std::int64_t>(mapped)));
            index = mapped;
        }
    }
}

void TerrainTile::limit_intersect_vertices() {
    ASSERT(is_intersect_mode());
    auto& vertices = intersect_mesh->vertices;
    if (vertices.size() <= UINT16_MAX) {
        return;
    }
    vertices.resize(UINT16_MAX);
    auto& faces = intersect_mesh->face_list.faces;
    for (auto remaining = faces.size(); remaining != 0; --remaining) {
        auto const& indices = faces[remaining - 1].vertices;
        auto const kept = indices[0] <= LAST_VALID_VERTEX_INDEX && indices[1] <= LAST_VALID_VERTEX_INDEX && indices[2] < UINT16_MAX;
        if (!kept) {
            faces.erase(faces.begin() + static_cast<std::ptrdiff_t>(remaining - 1));
        }
    }
}

void TerrainTile::rebuild_intersect_indices() {
    ASSERT(is_intersect_mode());
    auto& faces = intersect_mesh->face_list.faces;
    auto& index_buffer = intersect_mesh->index_buffer;
    auto& index_slice = intersect_mesh->index_slice;
    auto const face_count = faces.size();
    ASSERT(face_count < std::size_t(INT32_MAX / 3 - 1));
    auto const low_count = static_cast<std::uint32_t>(face_count);
    if (low_count == 0) {
        index_buffer.reset();
    } else {
        engine::RendererContextAcquisition acquisition(engine::Renderer::instance());
        auto const index_base = first_vertex - vertex_input_option;
        index_buffer.reset();
        index_buffer = engine::Renderer::instance()->create_index_buffer(false);
        auto* const buffer = index_buffer.get();
        buffer->lock();
        buffer->reserve_additional(static_cast<std::int32_t>(low_count * 3));
        for (std::size_t face_index = 0; face_index != face_count; ++face_index) {
            auto const& indices = faces[face_index].vertices;
            for (auto const index : indices) {
                buffer->push_back(static_cast<std::uint16_t>(index + index_base));
            }
        }
        buffer->unlock();
    }
    index_slice.buffer = index_buffer.get();
    index_slice.count = low_count * 3;
    index_slice.first = 0;
}

void TerrainTile::build_occupancy_mask() {
    auto const& owner = *terrain;
    auto const tile_world_size = static_cast<float>(owner.vertex_spacing * static_cast<double>(owner.tile_size));
    auto const cell_size = tile_world_size * 0.0078125f;
    auto const first_x = static_cast<float>(static_cast<double>(static_cast<float>(origin_x)) * owner.vertex_spacing - owner.half_size_x);
    auto const first_z = -static_cast<float>(static_cast<double>(static_cast<float>(origin_z)) * owner.vertex_spacing - owner.half_size_z);
    Vector3<float> const direction = {.x = 0.0f, .y = -1.0f, .z = 0.0f};
    auto const origin_y = bounding_box.center.y + bounding_box.half_extents.y + 1.0f;
    for (std::int32_t row = 0; row != OCCUPANCY_WIDTH; ++row) {
        auto const origin_z_position = first_z - (static_cast<float>(row) + 0.5f) * cell_size;
        for (std::int32_t column = 0; column != OCCUPANCY_WIDTH; ++column) {
            Vector3<float> const origin = {.x = (static_cast<float>(column) + 0.5f) * cell_size + first_x, .y = origin_y, .z = origin_z_position};
            engine::SceneQueryMode const mode{};
            auto const hit = tile_mesh->trace_ray(&origin, &direction, &mode);
            occupancy.set(column, row, !hit);
        }
    }
    std::int32_t source_row_base = 0;
    for (std::int32_t level = 1; level != 8; ++level) {
        auto const size = OCCUPANCY_WIDTH >> level;
        auto const destination_base = source_row_base + size * 2;
        auto const count = size > 1 ? size : 1;
        for (std::int32_t destination_row = 0; destination_row != count; ++destination_row) {
            auto const source_row = source_row_base + destination_row * 2;
            for (std::int32_t destination_column = 0; destination_column != count; ++destination_column) {
                auto const source_column = destination_column * 2;
                auto const destination_y = destination_row + destination_base;
                if (occupancy.get(source_column, source_row) || occupancy.get(source_column + 1, source_row) ||
                    occupancy.get(source_column, source_row + 1)) {
                    occupancy.set(destination_column, destination_y, true);
                    continue;
                }
                occupancy.set(destination_column, destination_y, occupancy.get(source_column + 1, source_row + 1));
            }
        }
        source_row_base = destination_base;
    }
}

void TerrainTile::remove_water_cutouts(std::int32_t owner) {
    std::erase_if(water_cutouts, [owner](TerrainWaterCutout const& cutout) { return cutout.owner_id == owner; });
}

namespace {
constexpr std::int32_t FIRST_NEW_VERTEX_INDEX = 3;

struct WaterCutoutTriangle {
    std::array<Vector3<float>, 3> corners;
};

struct WaterCutoutClip {
    std::vector<WaterCutoutTriangle> source;
    std::vector<WaterCutoutTriangle> current;
    std::vector<WaterCutoutTriangle> next;
    std::vector<WaterCutoutTriangle> result;

    void clip_inside(TunnelConvexIntersector const& tunnel);
};

Vector3<float> split_vertex(engine::TriangleSplit const& split, WaterCutoutTriangle const& triangle, std::int32_t index) {
    if (index == 0) {
        return triangle.corners[0];
    }
    if (index == 1) {
        return triangle.corners[1];
    }
    if (index == 2) {
        return triangle.corners[2];
    }
    ASSERT(index >= FIRST_NEW_VERTEX_INDEX);
    auto const& weights = split.weights[static_cast<std::size_t>(index - FIRST_NEW_VERTEX_INDEX)];
    auto const& first = triangle.corners[0];
    auto const& second = triangle.corners[1];
    auto const& third = triangle.corners[2];
    auto const z_first = weights[0] * first.z;
    auto const z_second = weights[1] * second.z;
    auto const z_sum = z_first + z_second;
    auto const z_third = weights[2] * third.z;
    auto const x_first = first.x * weights[0];
    auto const y_first = first.y * weights[0];
    auto const x_second = second.x * weights[1];
    auto const y_second = second.y * weights[1];
    auto const x_sum = x_first + x_second;
    auto const y_sum = y_first + y_second;
    auto const x_third = third.x * weights[2];
    auto const y_third = third.y * weights[2];
    return {.x = x_sum + x_third, .y = y_sum + y_third, .z = z_sum + z_third};
}
}

void WaterCutoutClip::clip_inside(TunnelConvexIntersector const& tunnel) {
    current = source;
    for (auto const& plane : tunnel.planes) {
        next.clear();
        for (auto const& triangle : current) {
            engine::TriangleSplit split;
            split.first_face_count = 0;
            split.second_face_count = 0;
            split.new_vertex_count = 0;
            split.split_triangle_by_plane(triangle.corners[0], triangle.corners[1], triangle.corners[2], plane);
            for (auto face_index = split.first_face_count; face_index < split.first_face_count + split.second_face_count; ++face_index) {
                auto& output = next.emplace_back();
                auto const& face = split.faces[static_cast<std::size_t>(face_index)];
                output.corners[0] = split_vertex(split, triangle, face.vertices[0]);
                output.corners[1] = split_vertex(split, triangle, face.vertices[1]);
                output.corners[2] = split_vertex(split, triangle, face.vertices[2]);
            }
        }
        std::swap(current, next);
    }
    result.insert(result.end(), current.begin(), current.end());
}

bool TerrainTile::apply_water_cutouts(engine::JobState& job, RefObjectList* tunnels, std::int32_t owner_id) {
    static_cast<void>(job);
    if ((resolution_flags & water_tile_flag) == 0) {
        return false;
    }
    RefObjectList overlapping;
    auto const tunnel_count = static_cast<std::int32_t>(tunnels->size());
    for (std::int32_t tunnel_index = 0; tunnel_index < tunnel_count; ++tunnel_index) {
        auto* const tunnel = tunnels->at(tunnel_index);
        if ((static_cast<TunnelConvexIntersector*>(tunnel)->bounds).overlaps(water_box)) {
            overlapping.append(tunnel);
        }
    }
    if (overlapping.elements.empty()) {
        return false;
    }
    auto applied = false;
    {
        WaterCutoutClip clip{};
        auto const minimum_x = water_box.center.x - water_box.half_extents.x;
        auto const maximum_x = water_box.center.x + water_box.half_extents.x;
        auto const minimum_z = water_box.center.z - water_box.half_extents.z;
        auto const maximum_z = water_box.center.z + water_box.half_extents.z;
        auto const height = water_box.center.y;
        clip.source.reserve(2);
        clip.source.push_back({{{{.x = minimum_x, .y = height, .z = minimum_z},
                                 {.x = minimum_x, .y = height, .z = maximum_z},
                                 {.x = maximum_x, .y = height, .z = maximum_z}}}});
        clip.source.push_back({{{{.x = minimum_x, .y = height, .z = minimum_z},
                                 {.x = maximum_x, .y = height, .z = maximum_z},
                                 {.x = maximum_x, .y = height, .z = minimum_z}}}});
        auto const overlapping_count = static_cast<std::int32_t>(overlapping.size());
        for (std::int32_t index = 0; index < overlapping_count; ++index) {
            clip.clip_inside(*static_cast<TunnelConvexIntersector*>(overlapping.at(index)));
        }
        if (!clip.result.empty()) {
            water_cutouts.reserve(water_cutouts.size() + clip.result.size());
            for (auto const& triangle : clip.result) {
                auto& cutout = water_cutouts.emplace_back();
                cutout.corners[0] = {.x = triangle.corners[0].x, .y = triangle.corners[0].z};
                cutout.corners[1] = {.x = triangle.corners[1].x, .y = triangle.corners[1].z};
                cutout.corners[2] = {.x = triangle.corners[2].x, .y = triangle.corners[2].z};
                cutout.owner_id = owner_id;
            }
            applied = true;
        }
    }
    return applied;
}
}
