#include "engine/moving_mesh_object.hpp"

#include "engine/allege.hpp"
#include "engine/collision_ray.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/face_list.hpp"
#include "engine/game_object.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/node_cache.hpp"
#include "engine/render_object.hpp"
#include "engine/standard_mesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

namespace engine {
namespace {
void update_bone_matrix(BoneMatrix& bone, MeshPart const& part, NodeRuntimeCacheNode const& cache_node) {
    bone.world = cache_node.world;
    bone.skin = bone.world * part.transform;
}

}

bool build_bone_matrices(std::vector<BoneMatrix>& bone_matrices, MeshBase* mesh, NodeCache* node_cache, double time) {
    if (mesh == nullptr) {
        bone_matrices.clear();
        return false;
    }
    auto const part_count = static_cast<std::uint64_t>(static_cast<std::int64_t>(mesh->part_count));
    if (mesh->part_count == 0) {
        if (bone_matrices.empty()) {
            return false;
        }
        bone_matrices.clear();
        return true;
    }
    auto const size = bone_matrices.size();
    auto const iterations = part_count > 1 ? part_count : 1;
    if (size == part_count) {
        ASSERT(!mesh->parts.empty());
        bool changed = false;
        for (std::uint64_t index = 0; index != iterations; ++index) {
            auto const& part = mesh->parts[index];
            IntrusivePointer<NodeRuntimeCacheNode> reference;
            node_cache->acquire_bone_node(part, time, reference);
            auto& bone = bone_matrices[index];
            if (reference->world != bone.world) {
                update_bone_matrix(bone, part, *reference.get());
                changed = true;
            }
        }
        return changed;
    }
    bone_matrices.resize(part_count);
    ASSERT(mesh->part_count != 0);
    ASSERT(!mesh->parts.empty());
    for (std::uint64_t index = 0; index != iterations; ++index) {
        auto const& part = mesh->parts[index];
        IntrusivePointer<NodeRuntimeCacheNode> reference;
        node_cache->acquire_bone_node(part, time, reference);
        update_bone_matrix(bone_matrices[index], part, *reference.get());
    }
    return true;
}

namespace {
constexpr auto ONE = 1.0f;
constexpr auto ZERO = 0.0f;
constexpr Vector4<float> PART_BOX_COLOR = {.x = ONE, .y = ONE, .z = ZERO, .w = ONE};

std::uint64_t saturated_unsigned(double value) {
    if (std::isnan(value) || value <= 0) {
        return 0;
    }
    if (value >= 0x1p64) {
        return std::numeric_limits<std::uint64_t>::max();
    }
    return static_cast<std::uint64_t>(value);
}
}

MovingMeshObject::MovingMeshObject(GameObjectFlag const* construction_flags, Model* new_model, MovingObject* new_parent)
    : MovingObject(construction_flags, new_model, new_parent) {}

MovingMeshObject::~MovingMeshObject() = default;

void MovingMeshObject::set_node(Node* node, MovingMeshObjectBoxCache* new_box_cache) {
    ASSERT(mesh_node == nullptr);
    ASSERT(node_cache_node == nullptr);
    set_has_parts(false);
    box_cache.reset();
    node_cache_node.reset();
    mesh_bounding_box = {};
    if (node != mesh_node.get()) {
        mesh_node = IntrusivePointer<Node>::retained(node);
    }
    if (node == nullptr) {
        return;
    }
    attach_node_cache_node(node);
    node_cache_node->update(0.0);
    set_world(node_cache_node->world, false);
    auto* const owner = node->owner.get();
    if (owner == nullptr) {
        return;
    }
    if (owner->mesh == nullptr) {
        return;
    }
    auto const mesh_reference = owner->mesh;
    GameObject::set_mesh(mesh_reference.get());
    auto* const mesh = static_cast<MeshBase*>(mesh_reference.get());
    if (mesh->part_count != 0) {
        set_has_parts(true);
        ASSERT(collision_geometry.get() == mesh);
        auto* const root = root_object();
        build_bone_matrices(bone_matrices, mesh, &root->node_cache, 0.0);
        if (new_box_cache != nullptr) {
            if (new_box_cache != box_cache.get()) {
                box_cache = IntrusivePointer<MovingMeshObjectBoxCache>::retained(new_box_cache);
            }
        } else {
            box_cache.reset(new MovingMeshObjectBoxCache());
            box_cache->build(mesh);
        }
    } else {
        mesh->compute_bounding_box(&mesh_bounding_box, nullptr);
    }
    flags |= bounds_state_flags;
    update_hierarchy(false, false, 0);
}

void MovingMeshObject::compute_local_bounding_box(OrientedBoundingBox* result) const {
    OrientedBoundingBox const* source = &mesh_bounding_box;
    if (has_flag(flags, GameObjectFlag::has_parts)) {
        auto const& cache = *box_cache;
        if (cache.boxes.empty()) {
            *result = {};
            return;
        }
        auto const scaled = std::floor((time - cache.start_time) * 10.0);
        std::size_t index = 0;
        if (!(scaled < 0)) {
            auto const count = cache.boxes.size();
            auto const requested = saturated_unsigned(scaled);
            index = count > requested ? requested : count - 1;
        }
        source = cache.boxes.data() + index;
    }
    *result = source->transformed(world);
}

void MovingMeshObject::set_local_frame(Matrix4x3rm<float> const* matrix) {
    local_frame = *matrix;
    for (auto const& child : children) {
        child->set_local_frame(matrix);
    }
    if (mesh_node == nullptr) {
        set_world(*matrix, false);
        return;
    }
    if (node_cache_node == nullptr) {
        set_world(*matrix, false);
    } else {
        auto combined = *matrix;
        combined *= node_cache_node->world;
        set_world(combined, false);
    }
    flags |= bounds_state_flags;
}

bool MovingMeshObject::set_animation_time(double new_time) {
    std::uint32_t changed = 0;
    if (mesh_node != nullptr) {
        time = new_time;
        auto recompute = node_cache_node->update(new_time);
        if (!recompute) {
            recompute = node_cache_node->world != applied_node_world;
        }
        if (recompute) {
            applied_node_world = node_cache_node->world;
            auto combined = local_frame;
            combined *= node_cache_node->world;
            set_world(combined, false);
            changed = 1;
        }
        if (has_flag(flags, GameObjectFlag::has_parts)) {
            if (build_bone_matrices(bone_matrices, collision_geometry.get(), root_node_cache(), new_time)) {
                changed = 1;
            }
        }
        if (changed != 0) {
            flags |= bounds_state_flags;
        }
    }
    std::uint32_t children_changed = 0;
    for (auto const& child : children) {
        children_changed |= child->set_animation_time(new_time) ? 1u : 0u;
    }
    return ((children_changed | changed) & 1) != 0;
}

void const* MovingMeshObject::identifier() const {
    return mesh_node.get();
}

void MovingMeshObject::draw_bounding_box(DynamicDraw* draw, DebugDrawFlag const* mode) {
    if (!has_flag(*mode, DebugDrawFlag::object_bounds)) {
        return;
    }
    auto const own_mode = *mode;
    GameObject::draw_bounding_box(draw, &own_mode);
    auto* const mesh = collision_geometry.get();
    if (mesh == nullptr) {
        return;
    }
    auto const part_count = static_cast<std::int64_t>(mesh->part_count);
    if (part_count == 0) {
        return;
    }
    draw->float_color = PART_BOX_COLOR;
    draw->current_color_type = VertexColorFormat::floating_point;
    auto* const parts = mesh->parts.data();
    std::int64_t index = 0;
    do {
        auto const& bounds = parts[index].bounds;
        OrientedBoundingBox const part_box = {
            .center = bounds.center,
            .half_extents = bounds.half_extents,
            .axes = {Vector3<float>{.x = ONE, .y = ZERO, .z = ZERO}, Vector3<float>{.x = ZERO, .y = ONE, .z = ZERO},
                     Vector3<float>{.x = ZERO, .y = ZERO, .z = ONE}},
        };
        ASSERT(bone_matrices.size() > static_cast<std::uint64_t>(index));
        auto const bone_box = part_box.transformed(bone_matrices[index].world);
        auto const world_box = bone_box.transformed(world);
        world_box.draw_edges(draw);
        ++index;
    } while (index != part_count);
}

bool MovingMeshObject::trace_skinned_triangle(std::int32_t const* triangle_vertices, std::int32_t triangle_index, Vector3<float> const* origin,
                                              Vector3<float> const* direction, float* maximum_distance, Vector3<float>* hit_position, Plane<float>* hit_plane,
                                              std::int32_t* hit_index) {
    auto* const mesh = collision_geometry.get();
    auto const* const skinning = mesh->skinning_weight_count != 0 ? mesh->skinning_weights.data() : nullptr;
    std::array<Vector3<float>, 3> corners;
    for (std::size_t corner = 0; corner != corners.size(); ++corner) {
        auto const vertex = static_cast<std::int64_t>(triangle_vertices[corner]);
        Vector3<float> point;
        mesh->get_vertex_position(vertex, &point);
        Matrix4x4<float> blended;
        blended.columns[3].w = 1.0f;
        auto const* const influences = skinning + vertex;
        for (auto const& influence : influences->influences) {
            if (influence.bone == -1 || influence.weight <= 0.0f) {
                break;
            }
            auto const bone = static_cast<std::int64_t>(influence.bone);
            ASSERT(bone_matrices.size() > static_cast<std::uint64_t>(bone));
            auto const& skin = bone_matrices[static_cast<std::size_t>(bone)].skin;
            for (std::size_t column = 0; column != 4; ++column) {
                auto& target = blended.columns[column];
                target.x = skin.rows[0][column] * influence.weight + target.x;
                target.y = skin.rows[1][column] * influence.weight + target.y;
                target.z = skin.rows[2][column] * influence.weight + target.z;
            }
        }
        transform_point_matrix4x4_dispatched(blended, point, corners[corner]);
    }
    float hit_time;
    auto const hit = trace_ray_triangle(origin, direction, &corners[0], &corners[1], &corners[2], &hit_time, hit_position, hit_plane, *maximum_distance);
    if (hit) {
        *maximum_distance = hit_time;
        *hit_index = triangle_index;
    }
    return hit;
}

bool MovingMeshObject::trace_bone_part(std::uint64_t part_index, Vector3<float> const* origin, Vector3<float> const* direction, SceneQueryMode const* trace_flags,
                                       float* maximum_distance, Vector3<float>* hit_position, Plane<float>* hit_plane, std::int32_t* hit_index) {
    auto* const mesh = collision_geometry.get();
    auto const* const skinning = mesh->skinning_weight_count != 0 ? mesh->skinning_weights.data() : nullptr;
    std::int32_t triangle_flags = 0;
    auto* const container = mesh->node_container();
    auto const triangle_total = static_cast<std::int32_t>(container->triangle_count());
    if (triangle_total < 1) {
        return false;
    }
    std::uint32_t any_hit = 0;
    for (std::int32_t triangle_index = 0; triangle_index != triangle_total; ++triangle_index) {
        auto* const triangles = mesh->node_container();
        std::array<std::int32_t, 3> vertices;
        if (!triangles->triangle_material_flags(triangle_index, vertices, triangle_flags)) {
            continue;
        }
        if ((static_cast<std::uint32_t>(triangle_flags) & reflection_masked_flag) != 0 && has_flag(*trace_flags, SceneQueryMode::skip_non_solid)) {
            continue;
        }
        if (!skinning[vertices[0]].influences_part(part_index) && !skinning[vertices[1]].influences_part(part_index) &&
            !skinning[vertices[2]].influences_part(part_index)) {
            continue;
        }
        auto const hit = trace_skinned_triangle(vertices.data(), triangle_index, origin, direction, maximum_distance, hit_position, hit_plane,
                                                hit_index);
        any_hit = (hit ? 1u : 0u) | any_hit;
    }
    return (any_hit & 1) != 0;
}

bool MovingMeshObject::trace_collision(MeshBase* collision, Vector3<float> const* origin, Vector3<float> const* direction,
                                       SceneQueryMode const* trace_flags, float* maximum_distance, Vector3<float>* hit_position,
                                       Plane<float>* hit_plane, std::int32_t* hit_index) {
    if (collision_geometry.get() != collision) {
        return false;
    }
    auto* const mesh = collision;
    auto const part_count = static_cast<std::int64_t>(mesh->part_count);
    if (part_count == 0) {
        return false;
    }
    ASSERT(static_cast<std::int64_t>(bone_matrices.size()) == part_count);
    if (mesh->part_count < 1) {
        return false;
    }
    auto* const parts = mesh->parts.data();
    std::uint32_t any_hit = 0;
    auto const count = static_cast<std::uint32_t>(part_count);
    for (std::uint64_t index = 0; index != count; ++index) {
        ASSERT(bone_matrices.size() > index);
        auto const transformed_bounds = parts[index].bounds.transformed(bone_matrices[index].world);
        if (!transformed_bounds.ray_hits_within(*maximum_distance, origin, direction)) {
            continue;
        }
        auto const flags_copy = *trace_flags;
        auto const hit = trace_bone_part(index, origin, direction, &flags_copy, maximum_distance, hit_position, hit_plane, hit_index);
        any_hit = ((hit ? 1u : 0u) | any_hit) & 1;
    }
    return (any_hit & 1) != 0;
}

void set_distance_fade(GameObject* node, bool recursive, float begin, float end) {
    auto* const object = static_cast<MovingMeshObject*>(node);
    object->minimum_visible_distance = begin;
    object->maximum_visible_distance = end;
    if (!recursive) {
        return;
    }
    if (object->children.empty()) {
        return;
    }
    for (auto const& child : object->children) {
        if (child == nullptr) {
            continue;
        }
        auto* const mesh_child = dynamic_cast<MovingMeshObject*>(child.get());
        if (mesh_child == nullptr) {
            continue;
        }
        set_distance_fade(mesh_child, true, begin, end);
    }
}

void MovingMeshObject::shrink_to_fit() {
    GameObject::shrink_to_fit();
    children.shrink_to_fit();
    bone_matrices.shrink_to_fit();
}

bool MovingMeshObject::outside_visible_distance(ViewState const& view, GameObject const& reference) const {
    if (maximum_visible_distance == 0) {
        return false;
    }
    auto const distance = view.level_of_detail_distance(reference.bounding_box.center);
    return distance < minimum_visible_distance || distance >= maximum_visible_distance;
}
}
