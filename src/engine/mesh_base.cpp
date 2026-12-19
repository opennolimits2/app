#include "engine/standard_mesh.hpp"

#include "engine/allege.hpp"
#include "engine/alpha_mask.hpp"
#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/collision_mesh.hpp"
#include "engine/collision_ray.hpp"
#include "engine/face_list.hpp"
#include "engine/foot_step_sound_setup.hpp"
#include "engine/frustum.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/graph_tools.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material.hpp"
#include "engine/matrix.hpp"
#include "engine/mesh_get_vertex_pos_at.hpp"
#include "engine/mesh_strip.hpp"
#include "engine/node.hpp"
#include "engine/node_cache.hpp"
#include "engine/node_runtime_cache_node.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/ref_object.hpp"
#include "engine/scene_model.hpp"
#include "engine/standard_face.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr std::uint32_t second_mode_flag = 0x800;
}

bool MeshBase::accepts_collision_part(std::uint32_t part_index, SceneQueryMode const* mode, void* context) {
    auto* const mesh = static_cast<MeshBase*>(context);
    auto* const faces = mesh->node_container();
    auto const count = faces->face_count();
    RefObject* slot;
    if (count > static_cast<std::int32_t>(part_index)) {
        slot = faces->face(static_cast<std::int32_t>(part_index))->material.get();
    } else {
        auto strip = faces->strips.begin();
        ASSERT(strip != faces->strips.end());
        auto remaining = static_cast<std::int32_t>(part_index) - count;
        while (true) {
            remaining -= strip->vertex_count - 2;
            if (remaining < 0) {
                break;
            }
            ++strip;
            ASSERT(strip != faces->strips.end());
        }
        slot = strip->material.get();
    }
    auto const* const material = static_cast<Material const*>(slot);
    if (material == nullptr) {
        return true;
    }
    auto accepted = true;
    if ((material->flags & reflection_masked_flag) != 0) {
        accepted = !has_flag(*mode, SceneQueryMode::skip_non_solid);
    }
    if ((material->flags & second_mode_flag) != 0) {
        accepted = !has_flag(*mode, SceneQueryMode::skip_no_shadow_receive) && accepted;
    }
    return accepted;
}

std::uint32_t MeshBase::query_collision(Matrix4x3rm<float> const* world, CollisionBox const* box, Vector3<float> const* direction, SceneQuery* query) {
    query->collision_geometry = this;
    auto const hit = collision_tree.traverse(&accepts_collision_part, this, world,
                                                                                  box, direction, query);
    query->collision_geometry = nullptr;
    return hit;
}

std::uint32_t MeshBase::query_aligned_collision(Matrix4x3rm<float> const* world, AlignedSweep const* sweep, SceneQuery* query) {
    query->collision_geometry = this;
    auto const hit = collision_tree.traverse_aligned(&accepts_collision_part, this, world, sweep, query);
    query->collision_geometry = nullptr;
    return hit;
}

namespace {
constexpr std::int32_t INTERPOLATED_COMPONENT_COUNT = 2;
}

bool MeshBase::accept_collision_ray_hit(std::uint32_t triangle_index, Vector3<float> const* hit_position, Vector3<float> const* normal,
                              SceneQueryMode const* mode, void* context) {
    auto* const collision = static_cast<MeshBase*>(context);
    IntrusivePointer<RefObject> material_holder;
    std::array<std::int32_t, 3> corners;
    auto* const mesh = collision->node_container();
    mesh->triangle(static_cast<std::int32_t>(triangle_index), corners, &material_holder);
    auto* const material = static_cast<Material*>(material_holder.get());
    if (material == nullptr) {
        return true;
    }
    if ((material->flags & reflection_masked_flag) != 0 && has_flag(*mode, SceneQueryMode::skip_non_solid)) {
        if (!has_flag(*mode, SceneQueryMode::alpha_test_non_solid)) {
            return false;
        }
        if (material->alpha_mask.width <= 0) {
            return false;
        }
    } else if (material->alpha_mask.width < 1) {
        return true;
    }
    Vertex first;
    Vertex second;
    Vertex third;
    collision->get_vertex(corners[0], &first);
    collision->get_vertex(corners[1], &second);
    collision->get_vertex(corners[2], &third);
    Vector2<float> coordinates;
    if (!interpolate_triangle_attributes(&first.position, &second.position, &third.position, normal, hit_position,
                                         INTERPOLATED_COMPONENT_COUNT, &first.texture_coordinates[0].x, &second.texture_coordinates[0].x,
                                         &third.texture_coordinates[0].x, &coordinates.x)) {
        return true;
    }
    coordinates = {.x = coordinates.x - std::floor(coordinates.x), .y = coordinates.y - std::floor(coordinates.y)};
    auto const width = material->alpha_mask.width;
    auto const height = material->alpha_mask.height;
    auto const column = static_cast<std::int32_t>(static_cast<float>(width) * coordinates.x);
    auto const row = static_cast<std::int32_t>(static_cast<float>(height) * coordinates.y);
    auto const clamp = [](std::int32_t value, std::int32_t extent) {
        auto const upper = value < extent - 1 ? value : extent - 1;
        return value > 0 ? upper : 0;
    };
    return material->alpha_mask.bit(clamp(column, width), clamp(row, height));
}

bool MeshBase::trace_ray(Vector3<float> const* origin, Vector3<float> const* direction, SceneQueryMode const* flags) {
    auto const mode = *flags;
    return collision_tree.intersect_ray(&accept_collision_ray_hit, &mode, this, origin, direction);
}

bool MeshBase::trace_ray_hit(Vector3<float> const* origin, Vector3<float> const* direction, SceneQueryMode const* trace_flags, float* maximum_distance,
                             Vector3<float>* hit_position, Plane<float>* hit_plane, std::int32_t* hit_index) {
    return collision_tree.trace_ray(&accept_collision_ray_hit, trace_flags, this, origin,
                                                                         direction, maximum_distance, hit_position, hit_plane, hit_index);
}

bool MeshBase::overlaps_frustum(Frustum const* frustum) const {
    return collision_tree_overlaps_frustum(&collision_tree, frustum);
}

bool MeshBase::overlaps_box(OrientedBoundingBox const* box) {
    return collision_tree_overlaps_box(&collision_tree, box);
}

void MeshBase::resize_parts(std::int32_t count, std::int32_t keep_existing) {
    if (count < 0 || part_count == count) {
        return;
    }
    if (keep_existing != 0) {
        parts.resize(static_cast<std::uint32_t>(count));
    } else {
        parts = std::vector<MeshPart>(static_cast<std::uint32_t>(count));
    }
    part_count = count;
}

void MeshBase::resize_skinning_weights(std::int32_t count, std::int32_t keep_existing) {
    if (count < 0 || skinning_weight_count == count) {
        return;
    }
    if (keep_existing != 0) {
        skinning_weights.resize(static_cast<std::uint32_t>(count));
    } else {
        skinning_weights = std::vector<VertexSkinning>(static_cast<std::uint32_t>(count));
    }
    skinning_weight_count = count;
}

void MeshBase::copy_to(MeshBase* destination) const {
    if (destination == this) {
        return;
    }
    destination->name = name;
    destination->resize_parts(part_count, 0);
    for (std::int32_t index = 0; index != part_count; ++index) {
        auto const& source_part = parts[index];
        auto& destination_part = destination->parts[index];
        destination_part.name = source_part.name;
        destination_part.transform = source_part.transform;
        destination_part.bone_node = source_part.bone_node;
        destination_part.bone_index = source_part.bone_index;
        destination_part.bounds = source_part.bounds;
    }
    auto const source_weight_count = static_cast<std::uint32_t>(skinning_weight_count);
    destination->resize_skinning_weights(skinning_weight_count, 0);
    for (std::uint32_t index = 0; index != source_weight_count; ++index) {
        destination->skinning_weights[index] = skinning_weights[index];
    }
    destination->mesh_flags = mesh_flags;
}

namespace {
constexpr float MINIMUM_HALF_EXTENT = 0x1p-22f;
}

void MeshBase::compute_bounding_box(OrientedBoundingBox* box, Matrix4x3rm<float> const* transform) {
    auto const count = get_vertex_count();
    {
        GraphTools::MeshGetVertexPosAt source(this, transform);
        GraphTools::fit_oriented_box(*box, static_cast<std::size_t>(static_cast<std::int64_t>(count)), source, this);
    }
    if (count == 0) {
        return;
    }
    box->half_extents.x = std::fmax(box->half_extents.x, MINIMUM_HALF_EXTENT);
    box->half_extents.y = std::fmax(box->half_extents.y, MINIMUM_HALF_EXTENT);
    box->half_extents.z = std::fmax(box->half_extents.z, MINIMUM_HALF_EXTENT);
}

void MeshBase::compute_axis_aligned_bounding_box(AxisAlignedBoundingBox* box, Matrix4x3rm<float> const* transform) {
    auto const count = get_vertex_count();
    auto const point_count = static_cast<std::int64_t>(get_vertex_count());
    {
        GraphTools::MeshGetVertexPosAt source(this, transform);
        box->set_from_points(static_cast<std::uint64_t>(point_count), &source);
    }
    if (count == 0) {
        return;
    }
    box->half_extents.x = std::fmax(box->half_extents.x, MINIMUM_HALF_EXTENT);
    box->half_extents.y = std::fmax(box->half_extents.y, MINIMUM_HALF_EXTENT);
    box->half_extents.z = std::fmax(box->half_extents.z, MINIMUM_HALF_EXTENT);
}

std::int32_t MeshBase::triangle_total() {
    auto* const container = node_container();
    std::int64_t total = container->face_count();
    for (auto const& strip : container->strips) {
        total = total + strip.vertex_count - 2;
    }
    ASSERT(static_cast<std::uint64_t>(total) < std::uint64_t(INT32_MAX));
    return static_cast<std::int32_t>(total);
}

void MeshBase::triangle_vertices(std::uint32_t triangle_index, Triangle* triangle_vertices, void* context) {
    auto const index = static_cast<std::int32_t>(triangle_index);
    auto* const owner = static_cast<MeshBase*>(context);
    auto* const container = owner->node_container();
    auto const direct_count = container->face_count();
    std::array<std::int32_t, 3> indices;
    if (direct_count > index) {
        auto const* const triangle = container->face(index);
        indices = triangle->vertices;
    } else {
        auto strip = container->strips.begin();
        ASSERT(strip != container->strips.end());
        auto position = index - direct_count;
        for (;;) {
            auto const remaining = position - (strip->vertex_count - 2);
            if (remaining < 0) {
                break;
            }
            ++strip;
            position = remaining;
            ASSERT(strip != container->strips.end());
        }
        auto const* const strip_vertices = strip->vertices.data() + position;
        if ((position & 1) != 0) {
            indices = {strip_vertices[2], strip_vertices[1], strip_vertices[0]};
        } else {
            indices = {strip_vertices[0], strip_vertices[1], strip_vertices[2]};
        }
    }
    owner->get_vertex_position(indices[0], &triangle_vertices->vertices[0]);
    owner->get_vertex_position(indices[1], &triangle_vertices->vertices[1]);
    owner->get_vertex_position(indices[2], &triangle_vertices->vertices[2]);
}

AxisAlignedBoundingBox const* MeshBase::bounds(JobState& job, FilePath& path) {
    if (alpha_masks_dirty) {
        alpha_masks_dirty = false;
        std::vector<IntrusivePointer<RefObject>> materials;
        IntrusivePointer<RefObject> material;
        RefObject* last = nullptr;
        auto const total = triangle_total();
        for (std::int32_t index = 0; index != total; ++index) {
            std::array<std::int32_t, 3> vertices;
            node_container()->triangle(index, vertices, &material);
            auto* const current = material.get();
            if (current == nullptr || current == last) {
                continue;
            }
            if (std::ranges::find(materials, current, &IntrusivePointer<RefObject>::get) == materials.end()) {
                materials.push_back(std::move(material));
            }
            last = current;
        }
        material.reset();
        for (auto const& entry : materials) {
            static_cast<Material*>(entry.get())->load_alpha_mask(job, path);
        }
    }
    if (!bounds_dirty) {
        return &collision_tree.bounds;
    }
    bounds_dirty = false;
    auto const triangle_count = triangle_total();
    auto const part_total = static_cast<std::uint32_t>(part_count);
    if (part_total != 0 && skinning_weight_count != 0 && !skinning_weights.empty()) {
        std::vector<Vector3<float>> positions;
        for (std::uint64_t part_index = 0; static_cast<std::int32_t>(part_total) >= 1 && part_index != part_total; ++part_index) {
            auto* const part_array = part_count != 0 ? parts.data() : nullptr;
            auto& part = part_array[part_index];
            auto const part_vertices = get_vertex_count();
            positions.clear();
            positions.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(part_vertices)));
            for (std::uint64_t vertex = 0; part_vertices >= 1 && vertex != static_cast<std::uint32_t>(part_vertices); ++vertex) {
                if (!skinning_weights[vertex].influences_part(part_index)) {
                    continue;
                }
                Vector3<float> point;
                get_vertex_position(static_cast<std::int32_t>(vertex), &point);
                Vector3<float> transformed;
                transform_point_matrix4x3rm_dispatched(part.transform, point, transformed);
                positions.push_back(transformed);
            }
            if (positions.empty()) {
                part.bounds = {};
                continue;
            }
            Vector3<float> minimum = positions[0];
            Vector3<float> maximum = positions[0];
            for (std::size_t index = 1; index != positions.size(); ++index) {
                extend_extent(positions[index].x, minimum.x, maximum.x);
                extend_extent(positions[index].y, minimum.y, maximum.y);
                extend_extent(positions[index].z, minimum.z, maximum.z);
            }
            part.bounds.set_from_minimum_and_maximum(minimum, maximum);
        }
    }
    if (triangle_count >= 1) {
        collision_tree.build(triangle_count, &triangle_vertices, this);
    } else {
        collision_tree.clear();
    }
    return &collision_tree.bounds;
}

void MeshBase::bake_node_transform(Node* node, bool relative_to_parent, Matrix4x3rm<float> const* pre_transform) {
    if (node == nullptr) {
        return;
    }
    NodeCache cache;
    auto reference = cache.acquire(node);
    reference->update(0.0);
    auto transform = reference->world;
    if (relative_to_parent && reference->parent != nullptr) {
        Matrix4x3rm<float> inverse;
        reference->parent->hierarchy.invert_affine_into(inverse);
        transform = inverse * transform;
    }
    if (pre_transform != nullptr) {
        transform = *pre_transform * transform;
    }
    Matrix4x3rm<float> normal;
    transform.normal_matrix_into(normal);
    transform_vertices(&transform, &normal);
}

bool MeshBase::has_opposite_vertex(Vertex const& vertex, Vertex const* candidates) {
    return vertex.is_opposite(candidates[0]) || vertex.is_opposite(candidates[1]) || vertex.is_opposite(candidates[2]);
}

void MeshBase::read_triangle_vertices(std::array<std::int32_t, 3> const& indices, std::array<Vertex, 3>& vertices) {
    for (std::size_t corner = 0; corner != 3; ++corner) {
        get_vertex(static_cast<std::uint32_t>(indices[corner]), &vertices[corner]);
    }
}

bool MeshBase::has_opposite_triangle(RefObject* material) {
    auto* const container = node_container();
    std::int64_t count = container->face_count();
    for (auto const& strip : container->strips) {
        count = count + strip.vertex_count - 2;
    }
    ASSERT(static_cast<std::uint64_t>(count) < std::uint64_t(INT32_MAX));
    auto const total = static_cast<std::int32_t>(count);
    if (total == 0) {
        return false;
    }
    IntrusivePointer<RefObject> holder;
    auto result = false;
    for (std::int32_t index = 0; index != total; ++index) {
        std::array<std::int32_t, 3> indices;
        node_container()->triangle(index, indices, &holder);
        if (holder.get() != material) {
            continue;
        }
        std::array<Vertex, 3> first;
        read_triangle_vertices(indices, first);
        result = false;
        auto more = true;
        for (std::int32_t other = 0;;) {
            if (index != other) {
                node_container()->triangle(other, indices, &holder);
                if (holder.get() == material) {
                    std::array<Vertex, 3> second;
                    read_triangle_vertices(indices, second);
                    if (has_opposite_vertex(first[0], second.data()) && has_opposite_vertex(first[1], second.data()) &&
                        has_opposite_vertex(first[2], second.data())) {
                        if (!more) {
                            break;
                        }
                        result = true;
                        break;
                    }
                }
            }
            ++other;
            more = other < total;
            if (other == total) {
                result = false;
                return false;
            }
        }
        if (!result) {
            return false;
        }
    }
    return result;
}

void MeshBase::apply_object_detail(std::int32_t level, char const* label) {
    auto const count = node_container()->face_count();
    if (count == 0) {
        return;
    }
    std::vector<StandardFace> entries(static_cast<std::size_t>(static_cast<std::int64_t>(count)));
    for (std::int32_t index = 0; index < count; ++index) {
        auto* const triangle = node_container()->face(static_cast<std::uint32_t>(index));
        entries[static_cast<std::size_t>(index)] = *triangle;
    }
    optimize_triangle_strips(static_cast<std::uint32_t>(level), entries, label);
    for (std::int32_t index = 0; index < count; ++index) {
        auto* const triangle = node_container()->face(static_cast<std::uint32_t>(index));
        *triangle = entries[static_cast<std::size_t>(index)];
    }
}

namespace {
constexpr std::uint32_t material_mask_shift = 3;

constexpr std::uint32_t material_mask_byte = 0xff;
}

FootStepMaterialMask MeshBase::triangle_foot_step_material_mask(std::int32_t index) const {
    FootStepMaterialMask mask;
    if (index < 0) {
        return mask;
    }
    auto* const counted = node_container();
    if (static_cast<std::int32_t>(counted->triangle_count()) <= index) {
        return mask;
    }
    IntrusivePointer<RefObject> material;
    std::array<std::int32_t, 3> vertices;
    node_container()->triangle(index, vertices, &material);
    auto* const object = material.get();
    if (object == nullptr) {
        return mask;
    }
    auto const* const sounds = static_cast<Material*>(object)->foot_step_sounds.get();
    if (sounds != nullptr) {
        mask.value = static_cast<std::int32_t>((static_cast<std::uint32_t>(sounds->material) & material_mask_byte) << material_mask_shift);
    }
    return mask;
}

StandardMesh* MeshBase::as_standard_mesh() {
    return nullptr;
}

EditableMesh* MeshBase::as_editable_mesh() {
    return nullptr;
}

bool MeshBase::set_vertex_position(std::int32_t, Vector3<float> const*) {
    return false;
}

bool MeshBase::get_vertex_attribute(MeshAttributeType, std::int32_t, std::int32_t, void*) const {
    return false;
}

bool MeshBase::set_vertex_attribute(MeshAttributeType, std::int32_t, std::int32_t, void const*) {
    return false;
}

void MeshBase::reorder_vertices_by_first_use() {
}

MeshBase::MeshBase() = default;

void MeshBase::set_name(std::string const& value) {
    name = value;
}

void MeshBase::set_name_text(char const* value) {
    name.assign(value);
}

MeshBase::~MeshBase() = default;

void MeshBase::get_vertex_position(std::int32_t index, Vector3<float>* result) const {
    Vertex vertex;
    get_vertex(index, &vertex);
    *result = vertex.position;
}

void MeshBase::transform_vertices(Matrix4x3rm<float> const*, Matrix4x3rm<float> const*) {
}

namespace {
constexpr auto MINIMUM_LENGTH = 0x1p-22f;
}

void MeshBase::accumulate_triangle_tangent_space(bool flipped, std::int32_t const* triangle, TangentSpaceCache& cache) const {
    Vertex first;
    Vertex second;
    Vertex third;
    get_vertex(triangle[0], &first);
    get_vertex(triangle[1], &second);
    get_vertex(triangle[2], &third);
    auto const set = flipped ? 1 : 0;
    auto const first_u = first.texture_coordinates[set].x;
    auto const first_v = first.texture_coordinates[set].y;
    auto const first_delta_u = second.texture_coordinates[set].x - first_u;
    auto const first_delta_v = second.texture_coordinates[set].y - first_v;
    auto const second_delta_u = third.texture_coordinates[set].x - first_u;
    auto const second_delta_v = third.texture_coordinates[set].y - first_v;
    auto const negated_second_delta_u = -second_delta_u;
    auto const negated_product = negated_second_delta_u * first_delta_v;
    auto const determinant = second_delta_v * first_delta_u + negated_product;
    Vector3<float> tangent = {.x = 0, .y = 0, .z = 0};
    Vector3<float> binormal = {.x = 0, .y = 0, .z = 0};
    if (std::fabs(determinant) >= MINIMUM_LENGTH) {
        auto const first_edge_x = second.position.x - first.position.x;
        auto const first_edge_y = second.position.y - first.position.y;
        auto const first_edge_z = second.position.z - first.position.z;
        auto const second_edge_x = third.position.x - first.position.x;
        auto const second_edge_y = third.position.y - first.position.y;
        auto const second_edge_z = third.position.z - first.position.z;
        auto const inverse = 1.0f / determinant;
        auto const negated_first_delta_v = -first_delta_v;
        tangent.x = (first_edge_x * second_delta_v + second_edge_x * negated_first_delta_v) * inverse;
        tangent.y = (first_edge_y * second_delta_v + second_edge_y * negated_first_delta_v) * inverse;
        tangent.z = (second_delta_v * first_edge_z + second_edge_z * negated_first_delta_v) * inverse;
        binormal.x = (second_edge_x * first_delta_u + first_edge_x * negated_second_delta_u) * inverse;
        binormal.y = (second_edge_y * first_delta_u + first_edge_y * negated_second_delta_u) * inverse;
        binormal.z = (first_delta_u * second_edge_z + first_edge_z * negated_second_delta_u) * inverse;
    }
    auto* const elements = cache.data();
    for (auto corner = 0; corner != 3; ++corner) {
        auto& element = elements[triangle[corner]];
        element.tangent.x = tangent.x + element.tangent.x;
        element.tangent.y = tangent.y + element.tangent.y;
        element.tangent.z = tangent.z + element.tangent.z;
        element.binormal.x = binormal.x + element.binormal.x;
        element.binormal.y = binormal.y + element.binormal.y;
        element.binormal.z = binormal.z + element.binormal.z;
    }
}

void MeshBase::build_tangent_cache(bool flipped, TangentSpaceCache& cache) const {
    auto const vertex_count = get_vertex_count();
    cache.assign(static_cast<std::size_t>(static_cast<std::int64_t>(vertex_count)), TangentSpace{});
    for (auto* node = node_container(); node != nullptr; node = node->next.get()) {
        auto const face_total = node->face_count();
        if (face_total >= 1) {
            auto face_index = std::int32_t{0};
            do {
                auto* const face = node->face(face_index);
                accumulate_triangle_tangent_space(flipped, face->vertices.data(), cache);
                ++face_index;
            } while (face_index != face_total);
        }
        for (auto const& strip : node->strips) {
            if (strip.vertex_count < 3) {
                continue;
            }
            auto const* const indices = strip.vertices.data();
            auto position = std::int64_t{2};
            do {
                std::array<std::int32_t, 3> triangle;
                if ((position & 1) == 0) {
                    triangle = {indices[position - 2], indices[position - 1], indices[position]};
                } else {
                    triangle = {indices[position], indices[position - 1], indices[position - 2]};
                }
                accumulate_triangle_tangent_space(flipped, triangle.data(), cache);
                ++position;
            } while (position < strip.vertex_count);
        }
    }
    if (vertex_count < 1) {
        return;
    }
    Vertex vertex;
    auto vertex_index = std::int32_t{0};
    auto const end = static_cast<std::uint64_t>(static_cast<std::uint32_t>(vertex_count));
    for (std::uint64_t position = 0; position != end; ++position, ++vertex_index) {
        auto* const space = &cache[position];
        get_vertex(vertex_index, &vertex);
        auto& tangent = space->tangent;
        auto& binormal = space->binormal;
        auto const& normal = vertex.normal;
        auto const tangent_length = std::sqrt(tangent.x * tangent.x + tangent.y * tangent.y + tangent.z * tangent.z);
        auto const binormal_length = std::sqrt(binormal.x * binormal.x + binormal.y * binormal.y + binormal.z * binormal.z);
        if (tangent_length < MINIMUM_LENGTH || binormal_length < MINIMUM_LENGTH) {
            perpendicular(normal, true, tangent);
            cross_dispatched(normal, tangent, binormal);
            continue;
        }
        auto const tangent_scale = 1.0f / tangent_length;
        auto const unit_tangent_x = tangent.x * tangent_scale;
        auto const unit_tangent_y = tangent.y * tangent_scale;
        auto const unit_tangent_z = tangent.z * tangent_scale;
        auto const binormal_scale = 1.0f / binormal_length;
        auto const unit_binormal_x = binormal.x * binormal_scale;
        auto const unit_binormal_y = binormal.y * binormal_scale;
        auto const unit_binormal_z = binormal.z * binormal_scale;
        auto const tangent_alignment = normal.x * unit_tangent_x + normal.y * unit_tangent_y + normal.z * unit_tangent_z;
        auto const binormal_alignment = normal.x * unit_binormal_x + normal.y * unit_binormal_y + normal.z * unit_binormal_z;
        Vector3<float> crossed;
        if (!(std::fabs(tangent_alignment) <= std::fabs(binormal_alignment))) {
            auto const removed_x = normal.x * binormal_alignment;
            auto const removed_y = normal.y * binormal_alignment;
            auto const removed_z = normal.z * binormal_alignment;
            auto const rest_x = unit_binormal_x - removed_x;
            auto const rest_y = unit_binormal_y - removed_y;
            auto const rest_z = unit_binormal_z - removed_z;
            auto const rest_length = std::sqrt(rest_x * rest_x + rest_y * rest_y + rest_z * rest_z);
            Vector3<float> orthogonal = {.x = 0, .y = 0, .z = 0};
            if (!(rest_length < MINIMUM_LENGTH)) {
                auto const rest_scale = 1.0f / rest_length;
                orthogonal.x = rest_x * rest_scale;
                orthogonal.y = rest_y * rest_scale;
                orthogonal.z = rest_z * rest_scale;
            }
            Vector3<float> const negated = {.x = -orthogonal.x, .y = -orthogonal.y, .z = -orthogonal.z};
            cross_dispatched(normal, negated, crossed);
            auto const alignment = tangent.x * crossed.x + tangent.y * crossed.y + tangent.z * crossed.z;
            tangent = crossed;
            binormal = orthogonal;
            if (alignment < 0.0f) {
                tangent = {.x = -crossed.x, .y = -crossed.y, .z = -crossed.z};
            }
            continue;
        }
        auto const removed_x = normal.x * tangent_alignment;
        auto const removed_y = normal.y * tangent_alignment;
        auto const removed_z = normal.z * tangent_alignment;
        auto const rest_x = unit_tangent_x - removed_x;
        auto const rest_y = unit_tangent_y - removed_y;
        auto const rest_z = unit_tangent_z - removed_z;
        auto const rest_length = std::sqrt(rest_x * rest_x + rest_y * rest_y + rest_z * rest_z);
        Vector3<float> orthogonal = {.x = 0, .y = 0, .z = 0};
        if (!(rest_length < MINIMUM_LENGTH)) {
            auto const rest_scale = 1.0f / rest_length;
            orthogonal.x = rest_x * rest_scale;
            orthogonal.y = rest_y * rest_scale;
            orthogonal.z = rest_z * rest_scale;
        }
        cross_dispatched(normal, orthogonal, crossed);
        auto const alignment = binormal.x * crossed.x + binormal.y * crossed.y + binormal.z * crossed.z;
        tangent = orthogonal;
        binormal = crossed;
        if (alignment < 0.0f) {
            binormal = {.x = -crossed.x, .y = -crossed.y, .z = -crossed.z};
        }
    }
}

Vector3<float> const* MeshBase::tangent(std::int32_t index, TangentSpaceCache& cache) const {
    auto const size = cache.size();
    auto const count = get_vertex_count();
    if (size != static_cast<std::size_t>(static_cast<std::int64_t>(count))) {
        auto const flipped = ((mesh_flags >> 1) & 1) != 0;
        cache.clear();
        build_tangent_cache(flipped, cache);
    }
    return &cache[static_cast<std::size_t>(index)].tangent;
}

Vector3<float> const* MeshBase::binormal(std::int32_t index, TangentSpaceCache& cache) const {
    auto const size = cache.size();
    auto const count = get_vertex_count();
    if (size != static_cast<std::size_t>(static_cast<std::int64_t>(count))) {
        auto const flipped = ((mesh_flags >> 1) & 1) != 0;
        cache.clear();
        build_tangent_cache(flipped, cache);
    }
    return &cache[static_cast<std::size_t>(index)].binormal;
}

void MeshBase::invalidate(MeshInvalidationFlag flags) {
    if (has_flag(flags, MeshInvalidationFlag::geometry | MeshInvalidationFlag::faces)) {
        bounds_dirty = true;
        collision_tree.clear();
    }
    if (has_flag(flags, MeshInvalidationFlag::faces | MeshInvalidationFlag::materials)) {
        alpha_masks_dirty = true;
    }
}

bool MeshBase::find_vertex_quad(std::int32_t source_index, VertexQuad& quad, Matrix4x3rm<float> const* position_transform) {
    auto* node = node_container();
    for (; node != nullptr; node = node->next.get()) {
        auto const count = node->face_count();
        if (count - 1 < 0 || !node->search_node(count, source_index, quad.indices.data())) {
            continue;
        }
        for (std::size_t corner = 0; corner < 4; ++corner) {
            Vertex vertex;
            get_vertex(quad.indices[corner], &vertex);
            if (position_transform != nullptr) {
                transform_point_matrix4x3rm_dispatched(*position_transform, vertex.position, quad.positions[corner]);
            } else {
                quad.positions[corner] = vertex.position;
            }
            quad.texture_coordinates[corner] = vertex.texture_coordinates[0];
        }
        auto const& positions = quad.positions;
        quad.center = {
            .x = (((positions[1].x + positions[0].x) + positions[2].x) + positions[3].x) * 0.25f,
            .y = (((positions[1].y + positions[0].y) + positions[2].y) + positions[3].y) * 0.25f,
            .z = (((positions[1].z + positions[0].z) + positions[2].z) + positions[3].z) * 0.25f,
        };
        return true;
    }
    return false;
}
}
