#include "nolimits/terrain.hpp"

#include "engine/allege.hpp"
#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/face_list.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/mesh_get_vertex_pos_at.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/ref_object.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_face_list.hpp"
#include "engine/standard_mesh.hpp"
#include "nolimits/ref_object_list.hpp"
#include "nolimits/tunnel_convex_intersector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr std::int32_t occupancy_width = 0x80;
constexpr std::int32_t occupancy_height = 0xff;
constexpr std::uint8_t half_resolution_flag = 0x8;
constexpr float tunnel_reach_center_height = 475.0f;
constexpr float tunnel_reach_half_height = 525.0f;

struct LayerLevelAttributes {
    std::int32_t level = 0;
    std::int32_t morph = 0;
};

constexpr std::array<LayerLevelAttributes, 8> layer_level_attributes = {{
    {.level = 1, .morph = 11},
    {.level = 2, .morph = 12},
    {.level = 3, .morph = 13},
    {.level = 4, .morph = 14},
    {.level = 5, .morph = 15},
    {.level = 6, .morph = 16},
    {.level = 7, .morph = 17},
    {.level = 8, .morph = 18},
}};

constexpr auto mesh_changed = engine::MeshInvalidationFlag::geometry | engine::MeshInvalidationFlag::faces;
}

bool TerrainTile::is_intersect_mode() const {
    return intersect_mesh != nullptr;
}

TerrainTile::TileMeshVertex const& TerrainTile::IntersectMesh::checked_vertex(std::int32_t index) const {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, vertices.size());
    return vertices[position];
}

bool TerrainTile::set_intersect_mode(bool enabled) {
    if (enabled == is_intersect_mode()) {
        return false;
    }
    static_cast<engine::MeshBase*>(tile_mesh.get())->invalidate(mesh_changed);
    if (!enabled) {
        occupancy.clear();
        intersect_mesh.reset();
        return true;
    }
    occupancy.resize(occupancy_width, occupancy_height);
    intersect_mesh = std::make_unique<IntersectMesh>();
    reset_intersect_mesh();
    return true;
}

void TerrainTile::reset_intersect_mesh() {
    ASSERT(is_intersect_mode());
    auto const& owner = *terrain;
    auto const vertex_count = terrain_vertex_total();
    auto& vertices = intersect_mesh->vertices;
    vertices.resize(static_cast<std::size_t>(vertex_count));
    std::array<std::uint8_t, 4> attribute_value;
    for (std::int32_t index = 0; index < vertex_count; ++index) {
        auto& vertex = vertices[static_cast<std::size_t>(index)];
        tile_vertex(index, vertex.vertex, false);
        for (std::size_t layer = 0; layer != layer_level_attributes.size(); ++layer) {
            tile_vertex_attribute(engine::MeshAttributeType::packed_color, layer_level_attributes[layer].level, index, attribute_value.data());
            vertex.layer_levels[layer] = attribute_value[0];
            tile_vertex_attribute(engine::MeshAttributeType::packed_color, layer_level_attributes[layer].morph, index, attribute_value.data());
            vertex.morph_layer_levels[layer] = attribute_value[0];
        }
        vertex.dominant_layer = owner.dominant_layer_at(vertex.vertex.position.x, vertex.vertex.position.z);
    }
    auto const& source = (resolution_flags & half_resolution_flag) != 0 ? owner.level_one_face_list : owner.level_zero_face_list;
    auto const triangle_count = static_cast<std::int32_t>(source.triangle_count());
    auto& faces = intersect_mesh->face_list.faces;
    faces.clear();
    faces.shrink_to_fit();
    faces.resize(static_cast<std::size_t>(triangle_count));
    engine::IntrusivePointer<engine::RefObject> material;
    for (std::int32_t index = 0; index < triangle_count; ++index) {
        auto& face = faces[static_cast<std::size_t>(index)];
        source.triangle(index, face.vertices, &material);
        face.material = material;
    }
    static_cast<engine::MeshBase*>(tile_mesh.get())->invalidate(mesh_changed);
}

bool TerrainTile::keep_reaching_tunnels(RefObjectList& candidates, bool fitted_bounds) {
    RefObjectList reaching;
    auto* const mesh = tile_mesh.get();
    auto const triangle_count = static_cast<std::int32_t>(mesh->node_container()->triangle_count());
    if (triangle_count >= 1) {
        auto box = bounding_box;
        if (fitted_bounds) {
            engine::GraphTools::MeshGetVertexPosAt positions(mesh, nullptr);
            engine::AxisAlignedBoundingBox fitted;
            fitted.set_from_points(static_cast<std::uint64_t>(static_cast<std::int64_t>(mesh->get_vertex_count())), &positions);
            box = {.center = fitted.center,
                   .half_extents = fitted.half_extents,
                   .axes = {{{.x = 1.0f, .y = 0.0f, .z = 0.0f}, {.x = 0.0f, .y = 1.0f, .z = 0.0f}, {.x = 0.0f, .y = 0.0f, .z = 1.0f}}}};
        }
        auto const reaches_surface = [&](TunnelConvexIntersector const& tunnel) {
            for (std::int32_t triangle_index = 0; triangle_index != triangle_count; ++triangle_index) {
                std::array<std::int32_t, 3> triangle;
                mesh->node_container()->triangle(triangle_index, triangle, nullptr);
                std::array<engine::Vector3<float>, 3> corners;
                mesh->get_vertex_position(triangle[0], &corners[0]);
                mesh->get_vertex_position(triangle[1], &corners[1]);
                mesh->get_vertex_position(triangle[2], &corners[2]);
                if (tunnel.reaches_triangle(corners[0], corners[1], corners[2])) {
                    return true;
                }
            }
            return false;
        };
        for (auto const& element : candidates.elements) {
            auto const& tunnel = static_cast<TunnelConvexIntersector const&>(*element);
            if (!box.intersects_axis_aligned_box(tunnel.bounds)) {
                continue;
            }
            if (is_intersect_mode() || reaches_surface(tunnel)) {
                reaching.append(element.get());
            }
        }
    }
    std::swap(candidates.elements, reaching.elements);
    return !candidates.empty();
}

bool TerrainTile::cut_all_faces_by_tunnels(RefObjectList const& tunnels) {
    auto const face_count = static_cast<std::int64_t>(intersect_mesh->face_list.faces.size());
    auto cut = false;
    for (auto face_index = face_count - 1; face_index >= 0; --face_index) {
        cut |= cut_face_by_tunnels(static_cast<std::size_t>(face_index), tunnels);
    }
    if (cut) {
        static_cast<engine::MeshBase*>(tile_mesh.get())->invalidate(mesh_changed);
    }
    return cut;
}

void TerrainTile::refresh_intersections(bool geometry_changed) {
    if (!geometry_changed) {
        if (!is_intersect_mode()) {
            return;
        }
        reset_intersect_mesh();
        cut_all_faces_by_tunnels(cutting_tunnels);
        limit_intersect_vertices();
        compact_intersect_vertices();
        return;
    }
    cutting_tunnels.elements.clear();
    if (nearby_tunnels.empty()) {
        return;
    }
    auto reaching = nearby_tunnels;
    if (is_intersect_mode()) {
        reset_intersect_mesh();
    }
    if (!keep_reaching_tunnels(reaching, true)) {
        set_intersect_mode(false);
        return;
    }
    set_intersect_mode(true);
    if (cut_all_faces_by_tunnels(reaching)) {
        cutting_tunnels = reaching;
    }
    limit_intersect_vertices();
    compact_intersect_vertices();
}

TunnelAttachment TerrainTile::attach_tunnels(engine::JobState& job, RefObjectList const& candidates) {
    auto reach = water_box;
    reach.center.y = tunnel_reach_center_height;
    reach.half_extents.y = tunnel_reach_half_height;
    RefObjectList touching;
    for (auto const& element : candidates.elements) {
        if (reach.overlaps(static_cast<TunnelConvexIntersector const&>(*element).bounds)) {
            touching.append(element.get());
        }
    }
    if (touching.empty()) {
        return TunnelAttachment::untouched;
    }
    nearby_tunnels.merge(touching);
    if (!keep_reaching_tunnels(touching, false)) {
        return TunnelAttachment::nearby;
    }
    auto const entered = set_intersect_mode(true);
    if (cut_all_faces_by_tunnels(touching)) {
        cutting_tunnels.merge(touching);
    } else if (!entered) {
        return TunnelAttachment::nearby;
    }
    limit_intersect_vertices();
    compact_intersect_vertices();
    rebuild_vertex_buffers(job, false);
    return TunnelAttachment::carved;
}

bool TerrainTile::detach_tunnels(engine::JobState& job, RefObjectList const& detached) {
    auto const previous_cutting_count = cutting_tunnels.size();
    for (auto const& element : detached.elements) {
        nearby_tunnels.remove(element.get());
        cutting_tunnels.remove(element.get());
    }
    if (!is_intersect_mode()) {
        return false;
    }
    if (cutting_tunnels.empty()) {
        set_intersect_mode(false);
        rebuild_vertex_buffers(job, false);
        return true;
    }
    if (cutting_tunnels.size() >= previous_cutting_count) {
        return false;
    }
    refresh_intersections(true);
    rebuild_vertex_buffers(job, true);
    return true;
}
}
