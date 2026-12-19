#include "engine/standard_mesh.hpp"

#include "engine/allege.hpp"
#include "engine/face_list.hpp"
#include "engine/foot_step_sound_setup.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/mesh_strip.hpp"
#include "engine/scene_model.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_face_list.hpp"
#include "engine/standard_face_material_less.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr std::uint32_t one_bits = 0x3f800000;
}

void StandardMesh::copy_floats(void* destination, void const* source, std::size_t count) {
    std::memcpy(destination, source, count * sizeof(float));
}

bool StandardMesh::get_vertex_attribute(MeshAttributeType type, std::int32_t attribute, std::int32_t index, void* output) const {
    auto const vertices_in_mesh = get_vertex_count();
    if (index < 0 || vertices_in_mesh <= index) {
        return false;
    }
    MeshAttribute const* found = nullptr;
    for (auto const& candidate : attributes) {
        if (candidate->attribute == attribute && candidate->count == vertices_in_mesh) {
            found = candidate.get();
            break;
        }
    }
    if (found == nullptr) {
        return false;
    }
    if (!valid_mesh_attribute_type(type)) {
        return false;
    }
    auto const position = static_cast<std::size_t>(static_cast<std::uint32_t>(index));
    if (type == MeshAttributeType::packed_color) {
        if (found->type != MeshAttributeType::packed_color) {
            return false;
        }
        std::memcpy(output, found->values.data() + position * sizeof(std::uint32_t), sizeof(std::uint32_t));
        return true;
    }
    if (found->type < MeshAttributeType::float1 || found->type > MeshAttributeType::float4) {
        return false;
    }
    auto const stored_floats = mesh_attribute_float_count(found->type);
    auto const requested_floats = mesh_attribute_float_count(type);
    auto const* const source = found->values.data() + position * stored_floats * sizeof(float);
    auto const copied = requested_floats < stored_floats ? requested_floats : stored_floats;
    copy_floats(output, source, copied);
    for (auto component = copied; component < requested_floats; ++component) {
        auto const bits = component == 3 ? one_bits : 0;
        std::memcpy(static_cast<std::byte*>(output) + component * sizeof(float), &bits, sizeof(bits));
    }
    return true;
}

MeshAttribute* StandardMesh::find_or_create_attribute(MeshAttributeType type, std::int32_t attribute, std::int32_t count) {
    if (count < 1) {
        return nullptr;
    }
    for (auto& candidate : attributes) {
        if (candidate->attribute == attribute) {
            attributes.erase(attributes.begin() + (&candidate - attributes.data()));
            break;
        }
    }
    auto created = std::make_unique<MeshAttribute>();
    created->initialize(type, attribute, count);
    auto* const result = created.get();
    attributes.push_back(std::move(created));
    return result;
}

bool StandardMesh::set_vertex_attribute(MeshAttributeType type, std::int32_t attribute, std::int32_t index, void const* input) {
    auto const vertices_in_mesh = get_vertex_count();
    if (index < 0 || vertices_in_mesh <= index) {
        return false;
    }
    MeshAttribute* found = nullptr;
    for (auto const& candidate : attributes) {
        if (candidate->attribute == attribute && candidate->count == vertices_in_mesh) {
            found = candidate.get();
            break;
        }
    }
    if (found == nullptr || found->type != type) {
        found = find_or_create_attribute(type, attribute, vertices_in_mesh);
        if (found == nullptr) {
            return false;
        }
        if (found->type != type) {
            return false;
        }
    }
    if (!valid_mesh_attribute_type(type)) {
        return false;
    }
    auto const position = static_cast<std::size_t>(static_cast<std::uint32_t>(index));
    auto* const destination = found->values.data() + position * mesh_attribute_element_size(type);
    if (type == MeshAttributeType::packed_color) {
        std::memcpy(destination, input, sizeof(std::uint32_t));
        return true;
    }
    copy_floats(destination, input, mesh_attribute_float_count(type));
    return true;
}

void StandardMesh::remove_node_entry(std::int32_t index, bool swap_with_last) {
    faces.remove_face(index, swap_with_last);
}

void StandardMesh::clear_vertices() {
    for (std::uint32_t index = 0; index < static_cast<std::uint32_t>(vertex_count); ++index) {
        auto& vertex = vertices[index];
        vertex = {};
        vertex.color = 0xff000000;
    }
    bounds_dirty = true;
    collision_tree.clear();
}

std::int32_t StandardMesh::get_vertex_count() const {
    return vertex_count;
}

void StandardMesh::get_vertex_position(std::int32_t index, Vector3<float>* result) const {
    *result = vertices[static_cast<std::uint32_t>(index)].position;
}

bool StandardMesh::set_vertex_position(std::int32_t index, Vector3<float> const* position) {
    vertices[static_cast<std::uint32_t>(index)].position = *position;
    return true;
}

FaceList* StandardMesh::node_container() const {
    return const_cast<StandardFaceList*>(&faces);
}

void StandardMesh::resize_node_entries(std::int32_t count, bool keep_existing) {
    faces.resize_faces(count, keep_existing);
}

void StandardMesh::get_vertex(std::int32_t index, Vertex* result) const {
    *result = vertices[static_cast<std::uint32_t>(index)];
}

void StandardMesh::set_vertex(std::int32_t index, Vertex const& vertex) {
    vertices[static_cast<std::uint32_t>(index)] = vertex;
}

void StandardMesh::set_node_entry(std::int32_t index, StandardFace const& entry) {
    faces.faces[index] = entry;
}

StandardMesh::StandardMesh() = default;

void StandardMesh::resize_vertices(std::int32_t new_count, bool keep_existing) {
    ASSERT(new_count >= 0);
    if (vertex_count == new_count) {
        return;
    }
    if (keep_existing) {
        vertices.resize(static_cast<std::uint32_t>(new_count));
        vertex_count = new_count;
        for (auto& attribute : attributes) {
            attribute->resize(new_count);
        }
    } else {
        vertices.assign(static_cast<std::uint32_t>(new_count), {});
        vertex_count = new_count;
        while (!attributes.empty()) {
            attributes.pop_back();
        }
    }
    bounds_dirty = true;
    collision_tree.clear();
}

std::int32_t StandardMesh::resolve_vertex(Vertex const& vertex) {
    auto const vertex_total = get_vertex_count();
    for (std::int32_t candidate = 0; candidate < vertex_total; ++candidate) {
        if (vertex == vertices[candidate]) {
            return candidate;
        }
    }
    resize_vertices(vertex_total + 1, true);
    vertices[vertex_total] = vertex;
    return vertex_total;
}

void StandardMesh::set_triangle(std::int32_t index, std::int32_t first, std::int32_t second, std::int32_t third, RefObject* material) {
    faces.faces[index] = StandardFace(first, second, third, material);
}

void StandardMesh::assign_material(RefObject* material) {
    auto const count = node_container()->face_count();
    for (std::int32_t index = 0; index < count; ++index) {
        auto* const container = node_container();
        auto* const entry = container->face(index);
        entry->material = IntrusivePointer<RefObject>::retained(material);
    }
}

IntrusivePointer<StandardMesh> StandardMesh::clone() const {
    auto copy = create_standard_mesh();
    copy_to(copy.get());
    auto const vertex_total = vertex_count;
    copy->resize_vertices(vertex_total, false);
    for (std::int32_t index = 0; index < vertex_total; ++index) {
        copy->vertices[index] = vertices[index];
    }
    auto const entry_total = node_container()->face_count();
    copy->resize_node_entries(entry_total, false);
    for (std::int32_t index = 0; index < entry_total; ++index) {
        copy->set_node_entry(index, *node_container()->face(index));
    }
    return copy;
}

StandardMesh::~StandardMesh() = default;

StandardMesh* StandardMesh::as_standard_mesh() {
    return this;
}

void StandardMesh::recompute_vertex_normals(bool only_zero_normals) {
    std::vector<std::uint8_t> flags;
    auto const count = static_cast<std::uint32_t>(vertex_count);
    if (only_zero_normals) {
        if (count != 0) {
            flags.assign(count, 0);
            for (std::size_t index = 0; index != count; ++index) {
                auto const& normal = vertices[index].normal;
                if (normal.x != 0.0f || normal.y != 0.0f || normal.z != 0.0f) {
                    continue;
                }
                flags[index] = 1;
            }
        }
    } else {
        for (std::size_t index = 0; index != count; ++index) {
            vertices[index].normal = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
        }
        if (count != 0) {
            flags.assign(count, 1);
        }
    }
    auto const triangle_total = static_cast<std::int32_t>(node_container()->triangle_count());
    for (std::int32_t triangle_index = 0; triangle_index != triangle_total; ++triangle_index) {
        std::array<std::int32_t, 3> corners;
        node_container()->triangle(triangle_index, corners, nullptr);
        auto const first = corners[0];
        auto const second = corners[1];
        auto const third = corners[2];
        auto const from_third = vertices[second].position - vertices[third].position;
        auto const from_first = vertices[second].position - vertices[first].position;
        Vector3<float> face;
        cross_dispatched(from_third, from_first, face);
        for (auto const corner : corners) {
            if (flags[static_cast<std::size_t>(corner)] == 0) {
                continue;
            }
            auto& normal = vertices[corner].normal;
            normal.x = face.x + normal.x;
            normal.y = face.y + normal.y;
            normal.z = face.z + normal.z;
        }
    }
    for (std::size_t index = 0; index != static_cast<std::uint32_t>(vertex_count); ++index) {
        if (flags[index] == 0) {
            continue;
        }
        auto& normal = vertices[index].normal;
        auto length = normal.y * normal.y;
        length = normal.x * normal.x + length;
        length = normal.z * normal.z + length;
        length = std::sqrt(length);
        if (!(length < 0x1p-22f)) {
            auto const scale = 1.0f / length;
            normal = {.x = normal.x * scale, .y = normal.y * scale, .z = normal.z * scale};
            continue;
        }
        normal = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    }
}

namespace {
constexpr std::uint32_t MAXIMUM_VERTEX_COUNT = 0x7ffffffe;
}

void StandardMesh::transform_vertices(Matrix4x3rm<float> const* position_matrix, Matrix4x3rm<float> const* normal_matrix) {
    auto const count = static_cast<std::uint32_t>(vertex_count);
    ASSERT(count <= MAXIMUM_VERTEX_COUNT);
    for (std::uint32_t index = 0; index != count; ++index) {
        Vertex vertex;
        get_vertex(index, &vertex);
        Vector3<float> transformed;
        transform_point_matrix4x3rm_dispatched(*position_matrix, vertex.position, transformed);
        vertex.position = transformed;
        auto const rotated = normal_matrix->rotate_vector(vertex.normal);
        auto const length = std::sqrt(rotated.x * rotated.x + rotated.y * rotated.y + rotated.z * rotated.z);
        if (!(length < 0x1p-22f)) {
            auto const inverse = 1.0f / length;
            vertex.normal = {.x = rotated.x * inverse, .y = rotated.y * inverse, .z = rotated.z * inverse};
        } else {
            vertex.normal = {.x = 0, .y = 0, .z = 0};
        }
        set_vertex(index, vertex);
    }
    bounds_dirty = true;
    collision_tree.clear();
}

void StandardMesh::fill_vertex_colors(std::uint32_t color) {
    for (std::int32_t index = 0; index < vertex_count; ++index) {
        vertices[index].color = color;
    }
}

namespace {
constexpr std::int32_t UNUSED_REMAP = -1;

struct FirstUseRemap {
    std::int32_t* remap;
    Vertex* compacted;
    std::vector<Vertex> const* source;
    std::int32_t count;
    std::int32_t used = 0;
    bool changed = false;

    void visit(std::int32_t& index_slot) {
        auto const old_index = static_cast<std::int64_t>(index_slot);
        ASSERT(static_cast<std::uint32_t>(old_index) < static_cast<std::uint32_t>(count));
        auto new_index = remap[old_index];
        if (new_index == UNUSED_REMAP) {
            new_index = used;
            ASSERT(new_index < count);
            remap[old_index] = new_index;
            compacted[new_index] = (*source)[static_cast<std::uint32_t>(old_index)];
            used = new_index + 1;
        }
        if (new_index != static_cast<std::int32_t>(old_index)) {
            index_slot = new_index;
            changed = true;
        }
    }
};
}

void StandardMesh::delete_doubled_faces(RefObject* material, bool verbose) {
    std::size_t deleted = 0;
    StandardFaceList* container = &faces;
    while (container != nullptr) {
        for (auto index = container->face_count() - 1; index >= 0; --index) {
            auto const* const face = container->face(index);
            if (face->material.get() != material) {
                continue;
            }
            std::array<Vertex, 3> first;
            read_triangle_vertices(face->vertices, first);
            for (auto other = index - 1; other >= 0; --other) {
                auto const* const candidate = container->face(other);
                if (candidate->material.get() != material) {
                    continue;
                }
                std::array<Vertex, 3> second;
                read_triangle_vertices(candidate->vertices, second);
                if (!has_opposite_vertex(first[0], second.data()) || !has_opposite_vertex(first[1], second.data()) ||
                    !has_opposite_vertex(first[2], second.data())) {
                    continue;
                }
                ASSERT(static_cast<std::size_t>(index) < container->faces.size());
                container->faces.erase(container->faces.begin() + index);
                ++deleted;
            }
        }
        if (container->next == nullptr) {
            break;
        }
        container = dynamic_cast<StandardFaceList*>(container->next.get());
    }
    if (verbose && deleted != 0) {
        log_verbose("%zu doubled faces deleted\n", deleted);
    }
}

void StandardMesh::remove_unreferenced_vertices() {
    auto const original_count = vertex_count;
    std::vector<std::uint8_t> used(static_cast<std::size_t>(original_count));
    for (FaceList* container = &faces; container != nullptr; container = container->next.get()) {
        auto const total = container->triangle_count();
        for (std::int32_t index = 0; index != static_cast<std::int32_t>(total); ++index) {
            auto const indices = container->triangle_vertex_indices(index);
            used[indices[0]] = 1;
            used[indices[1]] = 1;
            used[indices[2]] = 1;
        }
    }
    if (std::find(used.begin(), used.end(), 0) == used.end()) {
        return;
    }
    std::vector<std::int32_t> remap(static_cast<std::size_t>(original_count), -1);
    std::int32_t new_count = 0;
    for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(original_count); ++index) {
        if (used[index] == 0) {
            continue;
        }
        remap[index] = new_count;
        auto const target = static_cast<std::uint32_t>(new_count);
        if (index != target) {
            vertices[target] = vertices[index];
        }
        ++new_count;
    }
    if (static_cast<std::uint32_t>(vertex_count) != static_cast<std::uint32_t>(new_count)) {
        vertices.resize(static_cast<std::uint32_t>(new_count));
        vertex_count = new_count;
    }
    for (FaceList* container = &faces; container != nullptr; container = container->next.get()) {
        auto const triangle_total = container->face_count();
        for (std::int32_t index = 0; index < triangle_total; ++index) {
            auto* const triangle = container->face(index);
            for (auto& vertex : triangle->vertices) {
                vertex = remap.data()[vertex];
                ASSERT(vertex != -1);
            }
        }
        for (auto& strip : container->strips) {
            auto* const strip_vertices = strip.vertices.data();
            for (std::int32_t index = 0; index < strip.vertex_count; ++index) {
                strip_vertices[index] = remap.data()[strip_vertices[index]];
                ASSERT(strip_vertices[index] != -1);
            }
        }
    }
    if (skinning_weight_count < original_count) {
        return;
    }
    std::vector<VertexSkinning> compacted;
    compacted.reserve(static_cast<std::size_t>(new_count));
    for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(original_count); ++index) {
        if (used[index] == 0) {
            continue;
        }
        compacted.push_back(skinning_weights[index]);
    }
    ASSERT(static_cast<std::int32_t>(compacted.size()) == new_count);
    skinning_weights = std::move(compacted);
    skinning_weight_count = new_count;
}

void StandardMesh::reorder_vertices_by_first_use() {
    auto const count = static_cast<std::uint32_t>(vertex_count);
    ASSERT(count < std::uint64_t(INT32_MAX));
    if (count == 0) {
        return;
    }
    std::vector<Vertex> compacted(count);
    std::vector<std::int32_t> remap(count, UNUSED_REMAP);
    FirstUseRemap first_use = {.remap = remap.data(), .compacted = compacted.data(), .source = &vertices, .count = static_cast<std::int32_t>(count)};
    FaceList* container = &faces;
    while (container != nullptr) {
        auto const triangle_total = container->face_count();
        for (std::int32_t index = 0; index < triangle_total; ++index) {
            auto* const triangle = container->face(index);
            for (auto& vertex : triangle->vertices) {
                first_use.visit(vertex);
            }
        }
        for (auto& strip : container->strips) {
            auto* const strip_vertices = strip.vertices.data();
            for (std::int32_t index = 0; index < strip.vertex_count; ++index) {
                first_use.visit(strip_vertices[index]);
            }
        }
        if (container->next == nullptr) {
            break;
        }
        container = dynamic_cast<StandardFaceList*>(container->next.get());
    }
    if (!first_use.changed) {
        return;
    }
    auto const used = static_cast<std::uint32_t>(first_use.used);
    compacted.resize(used);
    vertices = std::move(compacted);
    vertex_count = static_cast<std::int32_t>(used);
    bounds_dirty = true;
    collision_tree.clear();
    alpha_masks_dirty = true;
}
}
