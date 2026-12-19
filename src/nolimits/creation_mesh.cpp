#include "nolimits/creation_mesh.hpp"

#include "engine/allege.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/graph_tools.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material.hpp"
#include "engine/optimized_collision_mesh.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/value_noise.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/creation_mesh_template.hpp"
#include "nolimits/creation_vertex.hpp"
#include "nolimits/final_render_model_materials.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/rail_profile_sweep.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr std::uint32_t non_solid_material_flag = 0x400;
}

std::int32_t CreationMesh::get_vertex_count() const {
    return static_cast<std::int32_t>(vertices.size());
}

void CreationMesh::get_vertex(std::int32_t index, engine::Vertex* result) const {
    auto const position = static_cast<std::size_t>(index);
    auto const size = vertices.size();
    ASSERT_VECTOR_INDEX(position, size);
    *result = vertices[position].vertex;
}

void CreationMesh::get_vertex_position(std::int32_t index, engine::Vector3<float>* result) const {
    auto const position = static_cast<std::size_t>(index);
    auto const size = vertices.size();
    ASSERT_VECTOR_INDEX(position, size);
    *result = vertices[position].vertex.position;
}

bool CreationMesh::set_vertex_position(std::int32_t index, engine::Vector3<float> const* position) {
    auto const element = static_cast<std::size_t>(index);
    auto const size = vertices.size();
    ASSERT_VECTOR_INDEX(element, size);
    vertices[element].vertex.position = *position;
    return true;
}

void CreationMesh::set_vertex(std::int32_t index, engine::Vertex const& vertex) {
    auto const element = static_cast<std::size_t>(index);
    auto const size = vertices.size();
    ASSERT_VECTOR_INDEX(element, size);
    vertices[element].vertex = vertex;
}

engine::FaceList* CreationMesh::node_container() const {
    return const_cast<engine::StandardFaceList*>(&faces);
}

engine::StandardFaceList* CreationMesh::active_face_list() {
    if (face_list_depth == 0) {
        return &faces;
    }
    return face_lists[face_list_depth - 1].get();
}

void CreationMesh::set_face_list_depth(std::size_t depth) {
    if (face_list_depth == depth) {
        return;
    }
    if (depth != 0) {
        if (face_lists.size() < depth) {
            face_lists.resize(depth);
        }
        auto& slot = face_lists[depth - 1];
        if (slot == nullptr) {
            slot = std::make_unique<engine::StandardFaceList>();
        }
    }
    face_list_depth = depth;
}

void CreationMesh::add_vertex(CreationVertex const& vertex) {
    vertices.push_back(vertex);
}

void CreationMesh::add_face(engine::StandardFace const& face) {
    active_face_list()->add(face);
}

engine::Vector3<float> const* CreationMesh::tangent(std::int32_t index, engine::TangentSpaceCache& cache) const {
    auto const element = static_cast<std::size_t>(index);
    auto const size = vertices.size();
    ASSERT_VECTOR_INDEX(element, size);
    auto const& vertex = vertices[element];
    if (!vertex.has_tangent_space) {
        return MeshBase::tangent(index, cache);
    }
    return &vertex.tangent;
}

engine::Vector3<float> const* CreationMesh::binormal(std::int32_t index, engine::TangentSpaceCache& cache) const {
    auto const element = static_cast<std::size_t>(index);
    auto const size = vertices.size();
    ASSERT_VECTOR_INDEX(element, size);
    auto const& vertex = vertices[element];
    if (!vertex.has_tangent_space) {
        return MeshBase::binormal(index, cache);
    }
    return &vertex.binormal;
}

void CreationMesh::merge_face_lists() {
    for (auto const& list : face_lists) {
        if (list == nullptr) {
            continue;
        }
        faces.faces.insert(faces.faces.end(), list->faces.begin(), list->faces.end());
    }
    face_lists.clear();
    face_list_depth = 0;
}

void CreationMesh::remove_unreferenced_vertices() {
    merge_face_lists();
    auto const vertex_count = vertices.size();
    std::vector<std::uint8_t> used_flags(vertex_count);
    for (auto& face : faces.faces) {
        used_flags[face.vertices[0]] = 1;
        used_flags[face.vertices[1]] = 1;
        used_flags[face.vertices[2]] = 1;
    }
    if (std::find(used_flags.begin(), used_flags.end(), 0) == used_flags.end()) {
        return;
    }
    std::vector<std::int32_t> remap(vertex_count, -1);
    std::size_t used = 0;
    for (std::size_t index = 0; index != vertex_count; ++index) {
        if (used_flags[index] == 0) {
            continue;
        }
        remap[index] = static_cast<std::int32_t>(used);
        if (index != used) {
            vertices[used] = vertices[index];
        }
        ++used;
    }
    vertices.resize(used);
    for (auto& face : faces.faces) {
        face.vertices[0] = remap[static_cast<std::int64_t>(face.vertices[0])];
        face.vertices[1] = remap[static_cast<std::int64_t>(face.vertices[1])];
        face.vertices[2] = remap[static_cast<std::int64_t>(face.vertices[2])];
    }
}

void CreationMesh::reorder_vertices_by_first_use() {
    for (auto const& list : face_lists) {
        if (list == nullptr) {
            continue;
        }
        faces.faces.insert(faces.faces.end(), list->faces.begin(), list->faces.end());
    }
    face_lists.clear();
    face_list_depth = 0;
    auto const vertex_count = vertices.size();
    ASSERT(vertex_count < INT32_MAX);
    if (static_cast<std::uint32_t>(vertex_count) == 0) {
        return;
    }
    auto const count = static_cast<std::int32_t>(vertex_count);
    std::vector<std::int32_t> remap(vertex_count, -1);
    std::vector<CreationVertex> compacted;
    compacted.reserve(vertex_count);
    std::int32_t used = 0;
    auto changed = false;
    auto const face_total = faces.face_count();
    for (std::int32_t face_index = 0; face_index < face_total; ++face_index) {
        auto* const face = faces.face(face_index);
        for (auto& face_vertex : face->vertices) {
            auto const old_index = static_cast<std::int64_t>(face_vertex);
            ASSERT(static_cast<std::int32_t>(old_index) < count);
            auto const mapped = remap[old_index];
            auto new_index = mapped;
            if (mapped == -1) {
                new_index = used;
                ASSERT(new_index < count);
                remap[old_index] = new_index;
                compacted.push_back(vertices[old_index]);
                used = new_index + 1;
            }
            if (new_index != static_cast<std::int32_t>(old_index)) {
                face_vertex = new_index;
                changed = true;
            }
        }
    }
    if (used < count || changed) {
        vertices = std::move(compacted);
    }
}

engine::IntrusivePointer<engine::MeshBase> CreationMesh::create_secondary_mesh(bool non_solid) const {
    engine::IntrusivePointer<engine::RefObject> material_holder;
    engine::IntrusivePointer<engine::InternalOptimizedCollisionMesh> created(new engine::InternalOptimizedCollisionMesh());
    engine::Material* material = nullptr;
    if (non_solid) {
        material = new engine::Material();
        material_holder.reset(material);
        material->flags |= non_solid_material_flag;
    }
    if (!vertices.empty()) {
        auto const count = vertices.size();
        auto& positions = created->vertices;
        positions.resize(count);
        for (std::size_t index = 0; index != count; ++index) {
            positions[index] = vertices[index].vertex.position;
        }
    }
    auto const& source_faces = faces;
    auto const face_total = source_faces.face_count();
    if (face_total != 0) {
        created->faces.reserve(face_total);
        for (std::int32_t index = 0; index < face_total; ++index) {
            if (material == nullptr) {
                created->faces.add(*source_faces.face(index));
                continue;
            }
            engine::StandardFace face = *source_faces.face(index);
            face.material = engine::IntrusivePointer<engine::RefObject>::retained(material);
            created->faces.add(face);
        }
    }
    return engine::IntrusivePointer<engine::MeshBase>(created.release_ownership());
}

void CreationMeshTemplate::append_model_to_builder(CreationMeshBuilder* builder, TextureMappingOptions const& options,
                                                     std::map<std::string, engine::IntrusivePointer<engine::RefObject>> const* replacement_materials) const {
    auto length_scale = 1.0f;
    if (!builder->matrices.empty()) {
        auto const& row = builder->matrices.back().rows[0];
        auto const squared_length = row[0] * row[0] + row[1] * row[1] + row[2] * row[2];
        if (squared_length > 0.0f) {
            length_scale = std::sqrt(squared_length);
        }
    }
    std::vector<std::uint8_t> used_vertices;
    auto jitter_u = 0.0f;
    auto jitter_v = 0.0f;
    auto mirrors_texture = false;
    auto const randomizes_texture_by_position = options.randomizes_offset;
    if (randomizes_texture_by_position) {
        auto const cell_x = static_cast<std::int32_t>(std::floor(options.offset_position.x));
        auto const cell_y = static_cast<std::int32_t>(std::floor(options.offset_position.y));
        auto const cell_z = static_cast<std::int32_t>(std::floor(options.offset_position.z));
        auto const noise_u = engine::value_noise_lattice(cell_x, cell_y, cell_z);
        auto const noise_v = engine::value_noise_lattice(cell_y, cell_z, cell_x);
        mirrors_texture = engine::value_noise_lattice(cell_z, cell_x, cell_y) >= 0.0f;
        jitter_u = 0.5f * noise_u + 0.5f;
        jitter_v = 0.5f * noise_v + 0.5f;
        if (!vertices.empty()) {
            used_vertices.resize(vertices.size(), 0);
        }
        for (auto const& face : faces) {
            auto* const material = static_cast<engine::Material const*>(face.material.get());
            if (material != nullptr) {
                if (((material->flags >> 16) & 0x8) != 0) {
                    continue;
                }
                if (is_automatic_material_name(material->name)) {
                    continue;
                }
            }
            used_vertices.data()[static_cast<std::int64_t>(face.vertices[0])] = 1;
            used_vertices.data()[static_cast<std::int64_t>(face.vertices[1])] = 1;
            used_vertices.data()[static_cast<std::int64_t>(face.vertices[2])] = 1;
        }
    }
    std::int32_t first_index = 0;
    if (!vertices.empty()) {
        auto const scale_u = options.scale.x * length_scale;
        auto const scale_v = options.scale.y * length_scale;
        auto const vertex_count = static_cast<std::size_t>(vertices.size());
        auto const copies = vertex_count > 1 ? vertex_count : 1;
        for (std::size_t index = 0; index != copies; ++index) {
            auto vertex = vertices[index];
            if (uses_builder_color) {
                vertex.color = builder->color;
            }
            if (randomizes_texture_by_position && used_vertices.data()[index] == 0) {
                auto const scaled_u = vertex.texture_coordinates[0].x * scale_u;
                auto const scaled_v = vertex.texture_coordinates[0].y * scale_v;
                vertex.texture_coordinates[0].x = jitter_u + scaled_u;
                vertex.texture_coordinates[0].y = jitter_v + scaled_v;
                if (mirrors_texture) {
                    vertex.texture_coordinates[0].x = -vertex.texture_coordinates[0].x;
                }
            }
            builder->normal = vertex.normal;
            builder->color = vertex.color;
            builder->texture_coordinate = vertex.texture_coordinates[0];
            builder->second_texture_coordinate = vertex.texture_coordinates[1];
            auto const added_index = builder->add_vertex(vertex.position);
            if (index == 0) {
                first_index = added_index;
            }
        }
    }
    auto const offset = static_cast<std::uint32_t>(first_index);
    for (auto const& source : faces) {
        engine::StandardFace face = source;
        face.vertices[0] = static_cast<std::int32_t>(static_cast<std::uint32_t>(face.vertices[0]) + offset);
        face.vertices[1] = static_cast<std::int32_t>(static_cast<std::uint32_t>(face.vertices[1]) + offset);
        face.vertices[2] = static_cast<std::int32_t>(static_cast<std::uint32_t>(face.vertices[2]) + offset);
        if (replacement_materials != nullptr && face.material != nullptr) {
            auto const replacement = replacement_materials->find(static_cast<engine::Material const*>(face.material.get())->name);
            if (replacement != replacement_materials->end()) {
                face.material = replacement->second;
            }
        }
        builder->mesh->active_face_list()->add(face);
    }
}

void CreationMesh::merge(CreationMesh const* other) {
    if (other == nullptr || other == this) {
        return;
    }
    auto const current_vertices = vertices.size();
    auto const added_vertices = other->vertices.size();
    ASSERT(current_vertices + added_vertices < INT32_MAX);
    vertices.insert(vertices.end(), other->vertices.begin(), other->vertices.end());
    auto const current_faces = faces.face_count();
    auto const added_faces = other->faces.face_count();
    ASSERT(static_cast<std::uint64_t>(static_cast<std::int64_t>(added_faces) + static_cast<std::int64_t>(current_faces)) < INT32_MAX);
    faces.reserve(added_faces + current_faces);
    if (added_faces < 1) {
        return;
    }
    auto const offset = static_cast<std::uint32_t>(current_vertices);
    for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(added_faces); ++index) {
        engine::StandardFace face = *other->faces.face(static_cast<std::int32_t>(index));
        face.vertices[0] = static_cast<std::int32_t>(static_cast<std::uint32_t>(face.vertices[0]) + offset);
        face.vertices[1] = static_cast<std::int32_t>(static_cast<std::uint32_t>(face.vertices[1]) + offset);
        face.vertices[2] = static_cast<std::int32_t>(static_cast<std::uint32_t>(face.vertices[2]) + offset);
        faces.add(face);
    }
}

bool CreationMesh::can_merge(CreationMesh const* other) const {
    if (other == nullptr || other == this) {
        return false;
    }
    auto const vertex_total = vertices.size() + other->vertices.size();
    if (vertex_total > INT32_MAX) {
        return false;
    }
    auto const face_total = static_cast<std::int64_t>(other->faces.face_count()) + static_cast<std::int64_t>(faces.face_count());
    return 0 <= face_total && face_total <= INT32_MAX;
}

void CreationMesh::resize_vertices(std::int32_t count, bool) {
    ASSERT(count >= 0);
    vertices.resize(static_cast<std::size_t>(static_cast<std::uint32_t>(count)));
}

void CreationMesh::resize_node_entries(std::int32_t count, bool keep_existing) {
    ASSERT(count >= 0);
    faces.resize_faces(count, keep_existing);
}

void CreationMesh::set_node_entry(std::int32_t index, engine::StandardFace const& entry) {
    auto const element = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    auto const size = faces.faces.size();
    ASSERT_VECTOR_INDEX(element, size);
    faces.faces[element] = entry;
}

void CreationMesh::remove_node_entry(std::int32_t index, bool swap_with_last) {
    auto const element = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    auto const size = faces.faces.size();
    ASSERT_VECTOR_INDEX(element, size);
    auto& entries = faces.faces;
    if (swap_with_last) {
        if (size > static_cast<std::size_t>(static_cast<std::int64_t>(index + 1))) {
            entries[element] = entries.back();
        }
        entries.pop_back();
        return;
    }
    entries.erase(entries.begin() + static_cast<std::ptrdiff_t>(element));
}

CreationMesh::CreationMesh() = default;

CreationMesh::~CreationMesh() = default;

CreationMeshTemplate::~CreationMeshTemplate() {
    clear();
}

void CreationMeshTemplate::append_model(CreationMeshBuilder* builder) const {
    append_model_to_builder(builder, {.scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f}}, nullptr);
}

void CreationMeshTemplate::clear() {
    materials.clear();
    vertices.clear();
    faces.clear();
    bounds = {};
    collision.reset();
}

engine::IntrusivePointer<engine::Material> CreationMeshTemplate::find_material(char const* name) const {
    for (auto const& slot : materials) {
        if (slot == nullptr) {
            continue;
        }
        if (slot->name != name) {
            continue;
        }
        return slot;
    }
    return {};
}

void CreationMeshTemplate::replace_material(engine::Material* previous, engine::RefObject* replacement) {
    if (materials.empty()) {
        return;
    }
    auto faces_pending = true;
    for (auto& slot : materials) {
        if (slot.get() != previous) {
            continue;
        }
        if (replacement != nullptr) {
            if (previous != static_cast<engine::Material*>(replacement)) {
                slot = engine::IntrusivePointer<engine::Material>::retained(static_cast<engine::Material*>(replacement));
            }
        } else if (previous != nullptr) {
            slot.reset();
        }
        if (faces_pending) {
            for (auto& face : faces) {
                if (face.material.get() == static_cast<engine::RefObject*>(previous)) {
                    face.material = engine::IntrusivePointer<engine::RefObject>::retained(replacement);
                }
            }
        }
        faces_pending = false;
    }
}

void CreationMeshTemplate::compact_vertices() {
    auto const vertex_count = vertices.size();
    ASSERT(vertex_count < std::size_t(INT32_MAX));
    if (static_cast<std::uint32_t>(vertex_count) == 0) {
        return;
    }
    auto const count = static_cast<std::int32_t>(vertex_count);
    std::vector<engine::Vertex> compacted(vertex_count);
    std::vector<std::int32_t> remap(vertex_count, -1);
    std::int32_t next = 0;
    auto changed = false;
    for (auto& face : faces) {
        for (auto& face_vertex : face.vertices) {
            auto const old_index = static_cast<std::int64_t>(face_vertex);
            ASSERT(face_vertex < count);
            auto mapped = remap[static_cast<std::size_t>(old_index)];
            if (mapped == -1) {
                ASSERT(next < count);
                remap[static_cast<std::size_t>(old_index)] = next;
                compacted[static_cast<std::size_t>(next)] = vertices[static_cast<std::size_t>(old_index)];
                mapped = next;
                ++next;
            }
            if (mapped != face_vertex) {
                face_vertex = mapped;
                changed = true;
            }
        }
    }
    if (!changed) {
        return;
    }
    vertices = std::move(compacted);
}

void CreationMeshTemplate::build_collision(engine::Model* model) {
    collision.reset();
    auto created = std::make_unique<TemplateCollision>();
    created->build_collision_nodes(model, 1);
    if (created->is_empty()) {
        return;
    }
    collision = std::move(created);
}

void CreationMeshTemplate::fill(TemplatePolygons* polygons, engine::MeshBase* mesh, engine::FilePath const* base_path, TextureMappingOptions const& options) {
    build_template_geometry(polygons, mesh, &vertices, &faces, &materials, options);
    engine::FilePath resolved;
    for (auto& entry : materials) {
        auto* const material = entry.get();
        auto const& texture = material->texture;
        if (texture.text.empty() || texture.text[0] == '/') {
            continue;
        }
        if (texture.protocol_separator() != -1) {
            continue;
        }
        resolved.assign(*base_path);
        resolved.append_path(texture);
        material->set_texture(resolved);
    }
    auto const vertex_count = static_cast<std::uint64_t>(vertices.size());
    engine::GraphTools::VectorGetVertexPosAt<std::vector<engine::Vertex>> source(&vertices);
    bounds.set_from_points(vertex_count, &source);
}
}
