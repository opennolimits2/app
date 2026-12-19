#include "engine/model.hpp"

#include "engine/allege.hpp"
#include "engine/face_list.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/material.hpp"
#include "engine/mesh_get_vertex_pos_at.hpp"
#include "engine/mesh_strip.hpp"
#include "engine/mutex.hpp"
#include "engine/node.hpp"
#include "engine/node_cache.hpp"
#include "engine/node_owner.hpp"
#include "engine/node_runtime_cache_node.hpp"
#include "engine/ref_object.hpp"
#include "engine/scene_model.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_face_list.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vertex.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr float MINIMUM_BOUNDING_HALF_EXTENT = 0x1p-22f;

constexpr std::uint32_t node_has_children_flag = 1;
constexpr std::uint32_t node_used_as_bone_flag = 2;
constexpr std::uint32_t material_in_use_flag = 0x8000;
}

Model::~Model() = default;

void Model::add_material(RefObject* material, bool allow_duplicates) {
    if (!allow_duplicates && std::ranges::find(materials, material, &IntrusivePointer<RefObject>::get) != materials.end()) {
        return;
    }
    materials.push_back(IntrusivePointer<RefObject>::retained(material));
}

void Model::add_mesh(MeshBase* mesh) {
    meshes.push_back(IntrusivePointer<MeshBase>::retained(mesh));
}

void Model::add_node(Node* node) {
    if (node == nullptr) {
        return;
    }
    nodes.push_back(IntrusivePointer<Node>::retained(node));
}

void Model::add_lightmap(RefObject* lightmap) {
    lightmaps.push_back(IntrusivePointer<RefObject>::retained(lightmap));
}

void Model::compact() {
    materials.shrink_to_fit();
    meshes.shrink_to_fit();
    nodes.shrink_to_fit();
    lightmaps.shrink_to_fit();
    source_path.text.shrink_to_fit();
}

void Model::update_material_list() {
    materials.clear();
    RefObject* previous_material = nullptr;
    IntrusivePointer<RefObject> current;
    for (auto const& mesh : meshes) {
        auto* part = mesh->node_container();
        for (; part != nullptr; part = part->next.get()) {
            std::int64_t triangle_total = part->face_count();
            for (auto const& strip : part->strips) {
                triangle_total = triangle_total + strip.vertex_count - 2;
            }
            ASSERT(static_cast<std::uint64_t>(triangle_total) < std::numeric_limits<std::int32_t>::max());
            auto const total = static_cast<std::int32_t>(triangle_total);
            for (std::int32_t index = 0; index != total; ++index) {
                auto remaining = index - part->face_count();
                RefObject* material;
                if (remaining < 0) {
                    material = part->face(index)->material.get();
                } else {
                    auto strip = part->strips.begin();
                    for (;;) {
                        ASSERT(strip != part->strips.end());
                        remaining -= strip->vertex_count - 2;
                        if (remaining < 0) {
                            break;
                        }
                        ++strip;
                    }
                    material = strip->material.get();
                }
                if (current.get() != material) {
                    current = IntrusivePointer<RefObject>::retained(material);
                }
                if (material == nullptr || material == previous_material) {
                    continue;
                }
                if (std::ranges::find(materials, material, &IntrusivePointer<RefObject>::get) == materials.end()) {
                    materials.push_back(IntrusivePointer<RefObject>::retained(material));
                }
                previous_material = material;
            }
        }
    }
}

void Model::build_key_caches() {
    for (auto const& node : nodes) {
        node->build_key_caches();
    }
}

void Model::remove_unused_materials() {
    shared_render_resources_mutex().lock();
    for (auto const& material : materials) {
        static_cast<Material*>(material.get())->flags &= ~material_in_use_flag;
    }
    IntrusivePointer<RefObject> current;
    for (auto const& mesh : meshes) {
        auto* part = mesh->node_container();
        for (; part != nullptr; part = part->next.get()) {
            std::int64_t triangle_total = part->face_count();
            for (auto const& strip : part->strips) {
                triangle_total = triangle_total + strip.vertex_count - 2;
            }
            ASSERT(static_cast<std::uint64_t>(triangle_total) < std::numeric_limits<std::int32_t>::max());
            auto const total = static_cast<std::int32_t>(triangle_total);
            for (std::int32_t index = 0; index != total; ++index) {
                auto remaining = index - part->face_count();
                RefObject* material;
                if (remaining < 0) {
                    material = part->face(index)->material.get();
                } else {
                    auto strip = part->strips.begin();
                    for (;;) {
                        ASSERT(strip != part->strips.end());
                        remaining -= strip->vertex_count - 2;
                        if (remaining < 0) {
                            break;
                        }
                        ++strip;
                    }
                    material = strip->material.get();
                }
                if (current.get() != material) {
                    current = IntrusivePointer<RefObject>::retained(material);
                }
                if (material != nullptr) {
                    static_cast<Material*>(material)->flags |= material_in_use_flag;
                }
            }
        }
    }
    ASSERT(materials.size() < INT32_MAX);
    for (auto remaining = materials.size(); remaining != 0; --remaining) {
        auto const position = materials.begin() + static_cast<std::uint32_t>(remaining - 1);
        auto* const material = static_cast<Material*>(position->get());
        if ((material->flags & material_in_use_flag) != 0) {
            material->flags &= ~material_in_use_flag;
            continue;
        }
        materials.erase(position);
    }
    shared_render_resources_mutex().unlock();
}

void Model::replace_material(RefObject* previous, RefObject* replacement, bool insert_when_missing) {
    if (previous == replacement) {
        return;
    }
    auto const held_previous = IntrusivePointer<RefObject>::retained(previous);
    auto const held_replacement = IntrusivePointer<RefObject>::retained(replacement);
    for (auto const& mesh : meshes) {
        auto const triangle_total = mesh->node_container()->face_count();
        for (std::int32_t index = 0; index < triangle_total; ++index) {
            auto* const part = mesh->node_container();
            auto* const triangle = part->face(index);
            if (triangle->material.get() == previous) {
                triangle->material = held_replacement;
            }
        }
        for (auto& strip : mesh->node_container()->strips) {
            if (strip.material.get() == previous) {
                strip.material = held_replacement;
            }
        }
    }
    if (previous != nullptr && insert_when_missing && replacement != nullptr) {
        auto found = false;
        for (auto& entry : materials) {
            if (entry.get() != previous) {
                continue;
            }
            entry = held_replacement;
            found = true;
        }
        if (!found) {
            materials.push_back(held_replacement);
        }
        return;
    }
    std::erase(materials, held_previous);
    if (replacement != nullptr && std::ranges::find(materials, held_replacement) == materials.end()) {
        materials.push_back(held_replacement);
    }
}

IntrusivePointer<Model> create_model() {
    return IntrusivePointer<Model>{new Model()};
}

IntrusivePointer<Node> create_node() {
    return IntrusivePointer<Node>{new Node()};
}

IntrusivePointer<Node> Model::create_mesh_node(MeshBase* mesh) {
    auto* const node = new Node();
    IntrusivePointer<Node> result{node};
    if (mesh != nullptr) {
        node->name = mesh->name;
    }
    auto owner = std::make_unique<NodeOwner>();
    owner->mesh = IntrusivePointer<MeshBase>::retained(mesh);
    node->owner = std::move(owner);
    add_node(node);
    return result;
}

std::size_t Model::mesh_count() const {
    return meshes.size();
}

std::size_t Model::material_count() const {
    return materials.size();
}

std::int32_t Model::mesh_index(MeshBase const* mesh) const {
    auto const count = meshes.size();
    if (static_cast<std::int32_t>(count) < 1) {
        return -1;
    }
    for (std::uint32_t position = 0; position != static_cast<std::uint32_t>(count); ++position) {
        if (meshes[position].get() == mesh) {
            return static_cast<std::int32_t>(position);
        }
    }
    return -1;
}

std::int32_t Model::material_index(RefObject const* material) const {
    auto const count = materials.size();
    if (static_cast<std::int32_t>(count) < 1) {
        return -1;
    }
    auto const low_count = static_cast<std::uint32_t>(count);
    for (std::uint64_t position = 0; position != low_count; ++position) {
        ASSERT(position != count);
        if (materials[position].get() == material) {
            return static_cast<std::int32_t>(position);
        }
    }
    return -1;
}

IntrusivePointer<RefObject> Model::material_reference(std::int32_t index) const {
     auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, materials.size());
    return materials[position];
}

std::size_t Model::node_count() const {
    return nodes.size();
}

Node* Model::node_at(std::int32_t index) const {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, nodes.size());
    return nodes[position].get();
}

IntrusivePointer<Node> Model::node_reference(std::int32_t index) const {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, nodes.size());
    return nodes[position];
}

void Model::clear_node_key_frames() {
    for (auto const& node : nodes) {
        node->clear_key_frames();
    }
}

MeshBase* Model::mesh_at(std::int32_t index) const {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, meshes.size());
    return meshes[position].get();
}

void Model::for_each_mesh(std::function<void(MeshBase&)> const& function) const {
    auto const* const end = meshes.data() + meshes.size();
    for (auto const* position = meshes.data(); position != end; ++position) {
        if (*position != nullptr) {
            function(**position);
        }
    }
}

Material* Model::material_at(std::int32_t index) const {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, materials.size());
    return static_cast<Material*>(materials[position].get());
}

void Model::compute_bounding_box(AxisAlignedBoundingBox* box, Matrix4x3rm<float> const* transform, double time) {
    *box = AxisAlignedBoundingBox{};
    auto first = true;
    for (auto const& node : nodes) {
        auto* const owner = node->owner.get();
        if (owner == nullptr) {
            continue;
        }
        auto* const mesh = owner->mesh.get();
        if (mesh == nullptr) {
            continue;
        }
        if (mesh->get_vertex_count() < 1) {
            continue;
        }
        NodeCache cache;
        auto const runtime = cache.acquire(node.get());
        runtime->update(time);
        auto const* const world = &runtime->world;
        auto const identity = world->is_identity();
        Matrix4x3rm<float> combined;
        Matrix4x3rm<float> const* matrix = world;
        if (transform != nullptr && !identity) {
            combined = *transform * *world;
            matrix = &combined;
        } else if (identity) {
            matrix = transform;
        }
        auto const vertex_total = mesh->get_vertex_count();
        auto const point_total = mesh->get_vertex_count();
        AxisAlignedBoundingBox node_box;
        {
            GraphTools::MeshGetVertexPosAt source(mesh, matrix);
            node_box.set_from_points(static_cast<std::uint64_t>(static_cast<std::int64_t>(point_total)), &source);
        }
        if (vertex_total != 0) {
            node_box.half_extents.x = std::fmax(node_box.half_extents.x, MINIMUM_BOUNDING_HALF_EXTENT);
            node_box.half_extents.y = std::fmax(node_box.half_extents.y, MINIMUM_BOUNDING_HALF_EXTENT);
            node_box.half_extents.z = std::fmax(node_box.half_extents.z, MINIMUM_BOUNDING_HALF_EXTENT);
        }
        if (first) {
            *box = node_box;
        } else {
            box->merge(node_box);
        }
        first = false;
    }
}

bool Model::has_meshes() const {
    return meshes.begin() != meshes.end();
}

std::int32_t Model::node_count_of_mesh(MeshBase const* mesh) const {
    std::int32_t count = 0;
    for (auto const& node : nodes) {
        auto const* const owner = node->owner.get();
        if (owner == nullptr) {
            continue;
        }
        if (owner->mesh.get() == mesh) {
            ++count;
        }
    }
    return count;
}

bool Model::is_bone_node(Node const* node) const {
    for (auto const& mesh : meshes) {
        auto const count = mesh->part_count;
        if (count == 0) {
            continue;
        }
        auto const* const parts = mesh->parts.data();
        if (parts == nullptr || count < 1) {
            continue;
        }
        for (std::int32_t index = 0; index != count; ++index) {
            if (parts[index].bone_node == node) {
                return true;
            }
        }
    }
    return false;
}

bool Model::has_child_node(Node const* parent) const {
    for (auto const& node : nodes) {
        if (node->parent.get() == parent) {
            return true;
        }
    }
    return false;
}

IntrusivePointer<MeshBase> Model::mesh_reference(std::int32_t index) const {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, meshes.size());
    return meshes[position];
}

bool Model::mesh_has_scaling(MeshBase const* mesh) const {
    auto const count = nodes.size();
    if (static_cast<std::int32_t>(count) < 1) {
        return false;
    }
    auto const signed_count = static_cast<std::int64_t>(static_cast<std::int32_t>(count));
    bool found = false;
    std::size_t index = 0;
    while (true) {
        ASSERT(index != count);
        auto const* const owner = nodes[index]->owner.get();
        if (owner != nullptr && owner->mesh.get() == mesh) {
            for (auto const* node = nodes[index].get(); node != nullptr; node = node->parent.get()) {
                auto const key_count = static_cast<std::int32_t>(node->scale_keys.size());
                if (key_count < 1) {
                    continue;
                }
                for (std::uint32_t key = 0; key != static_cast<std::uint32_t>(key_count); ++key) {
                    auto const& value = node->scale_keys[key].value;
                    if (value.x != 1.0f || value.y != 1.0f || value.z != 1.0f) {
                        found = true;
                        break;
                    }
                }
            }
        }
        ++index;
        if (static_cast<std::int64_t>(index) >= signed_count || found) {
            return found;
        }
    }
}

IntrusivePointer<Node> Model::node_of_mesh(MeshBase const* mesh) const {
    for (auto const& node : nodes) {
        auto const* const owner = node->owner.get();
        if (owner == nullptr) {
            continue;
        }
        if (owner->mesh.get() != mesh) {
            continue;
        }
        return node;
    }
    return {};
}

void Model::remove_mesh(std::int32_t index) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, meshes.size());
    auto count = static_cast<std::int32_t>(nodes.size());
    if (count >= 1) {
        auto* const mesh = meshes[position].get();
        while (count > 0) {
            auto removed = false;
            for (std::int64_t node_index = 0; node_index < static_cast<std::int64_t>(count); ++node_index) {
                auto const node_position = static_cast<std::size_t>(node_index);
                ASSERT_VECTOR_INDEX(node_position, nodes.size());
                auto const node = nodes[node_position];
                auto const* const owner = node->owner.get();
                if (owner == nullptr || owner->mesh.get() != mesh) {
                    continue;
                }
                remove_node(static_cast<std::int32_t>(node_index), 0);
                removed = true;
                break;
            }
            if (!removed) {
                break;
            }
            count = static_cast<std::int32_t>(nodes.size());
        }
    }
    meshes.erase(meshes.begin() + static_cast<std::ptrdiff_t>(position));
}

void Model::rebuild_mesh_list() {
    meshes.clear();
    for (auto const& node : nodes) {
        auto const* const owner = node->owner.get();
        if (owner == nullptr) {
            continue;
        }
        auto* const mesh = owner->mesh.get();
        if (mesh == nullptr) {
            continue;
        }
        if (std::ranges::find(meshes, mesh, &IntrusivePointer<MeshBase>::get) != meshes.end()) {
            continue;
        }
        meshes.push_back(owner->mesh);
    }
}

void Model::remove_node_object(Node const* node) {
    auto const found = std::ranges::find(nodes, node, &IntrusivePointer<Node>::get);
    if (found == nodes.end()) {
        return;
    }
    remove_node(static_cast<std::int32_t>(found - nodes.begin()), 0);
}

void Model::remove_mesh_object(MeshBase const* mesh) {
    ASSERT(meshes.size() < INT32_MAX);
    auto const found = std::ranges::find(meshes, mesh, &IntrusivePointer<MeshBase>::get);
    ASSERT(found != meshes.end());
    remove_mesh(static_cast<std::int32_t>(found - meshes.begin()));
}

void Model::mark_skinned_mesh_nodes() {
    for (auto const& mesh : meshes) {
        if (mesh->part_count == 0) {
            continue;
        }
        for (auto const& node : nodes) {
            auto const* const owner = node->owner.get();
            if (owner != nullptr && owner->mesh.get() == mesh.get()) {
                node->flags |= NodeFlag::skinned;
            }
        }
    }
}

void Model::remove_node(std::int32_t index, std::uint32_t flags) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    auto const size = nodes.size();
    ASSERT_VECTOR_INDEX(position, size);
    auto* const node = nodes[position].get();
    if ((flags & node_has_children_flag) == 0) {
        for (auto const& other : nodes) {
            if (other->parent.get() == node && other->parent != nullptr) {
                other->parent.reset();
            }
        }
    }
    nodes.erase(nodes.begin() + static_cast<std::ptrdiff_t>(position));
    if ((flags & node_used_as_bone_flag) != 0) {
        return;
    }
    for (auto const& mesh : meshes) {
        for (std::int32_t part_index = 0; part_index < mesh->part_count; ++part_index) {
            auto& part = mesh->parts[part_index];
            if (part.bone_node == node) {
                part.bone_node = nullptr;
            }
        }
    }
}

void Model::append_model(Model* other) {
    if (other == this) {
        return;
    }
    auto const material_total = other->materials.size();
    materials.reserve(materials.size() + material_total);
    for (std::size_t index = 0; index < material_total; ++index) {
        add_material(other->materials[index].get(), false);
    }
    other->materials.clear();
    auto const node_total = other->nodes.size();
    nodes.reserve(nodes.size() + node_total);
    for (std::size_t index = 0; index < node_total; ++index) {
        add_node(other->nodes[index].get());
    }
    other->nodes.clear();
    auto const mesh_total = other->meshes.size();
    meshes.reserve(meshes.size() + mesh_total);
    for (std::size_t index = 0; index < mesh_total; ++index) {
        meshes.push_back(other->meshes[index]);
    }
    other->meshes.clear();
}

void Model::merge_meshes() {
    auto const selection = meshes;
    merge_meshes(selection);
}

void Model::merge_meshes(std::vector<IntrusivePointer<MeshBase>> const& selection) {
    if (selection.size() < 2) {
        return;
    }
    IntrusivePointer<StandardMesh> merged = create_standard_mesh();
    std::int64_t face_sum = 0;
    std::int64_t vertex_sum = 0;
    for (auto const& mesh : selection) {
        auto* const container = mesh->node_container();
        auto const faces = container->face_count();
        auto const vertices = mesh->get_vertex_count();
        face_sum += faces;
        vertex_sum += vertices;
    }
    ASSERT(static_cast<std::uint64_t>(face_sum) < std::uint64_t(INT32_MAX));
    ASSERT(static_cast<std::uint64_t>(vertex_sum) < std::uint64_t(INT32_MAX));
    merged->resize_node_entries(static_cast<std::int32_t>(face_sum), 0);
    merged->resize_vertices(static_cast<std::int32_t>(vertex_sum), false);
    std::int64_t face_offset = 0;
    std::int64_t vertex_offset = 0;
    for (auto const& mesh : selection) {
        auto* const standard_mesh = mesh->as_standard_mesh();
        auto* const container = mesh->node_container();
        auto const face_count = container->face_count();
        if (face_count >= 1) {
            auto* destination = merged->faces.faces.data() + face_offset;
            auto const offset = static_cast<std::uint32_t>(vertex_offset);
            for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(face_count); ++index) {
                auto* const entry_container = mesh->node_container();
                auto const* const entry = entry_container->face(index);
                *destination = *entry;
                destination->vertices[0] = static_cast<std::int32_t>(static_cast<std::uint32_t>(destination->vertices[0]) + offset);
                destination->vertices[1] = static_cast<std::int32_t>(static_cast<std::uint32_t>(destination->vertices[1]) + offset);
                destination->vertices[2] = static_cast<std::int32_t>(static_cast<std::uint32_t>(destination->vertices[2]) + offset);
                ++destination;
            }
        }
        auto const vertex_count = mesh->get_vertex_count();
        auto* const vertices = merged->vertices.data();
        if (standard_mesh != nullptr) {
            std::copy_n(standard_mesh->vertices.begin(), vertex_count, vertices + vertex_offset);
            if (standard_mesh->attributes.begin() != standard_mesh->attributes.end() && vertex_count >= 1) {
                std::uint32_t color = 0;
                Vector2<float> coordinates;
                for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(vertex_count); ++index) {
                    auto const merged_index = static_cast<std::int32_t>(static_cast<std::uint32_t>(vertex_offset) + index);
                    if (standard_mesh->get_vertex_attribute(MeshAttributeType::packed_color, 0, index, &color)) {
                        merged->set_vertex_attribute(MeshAttributeType::packed_color, 0, merged_index, &color);
                    }
                    if (standard_mesh->get_vertex_attribute(MeshAttributeType::float2, 1, index, &coordinates)) {
                        merged->set_vertex_attribute(MeshAttributeType::float2, 1, merged_index, &coordinates);
                    }
                    if (standard_mesh->get_vertex_attribute(MeshAttributeType::float2, 2, index, &coordinates)) {
                        merged->set_vertex_attribute(MeshAttributeType::float2, 2, merged_index, &coordinates);
                    }
                }
            }
        } else if (vertex_count >= 1) {
            auto* destination = vertices + vertex_offset;
            for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(vertex_count); ++index) {
                mesh->get_vertex(index, destination);
                ++destination;
            }
        }
        face_offset += face_count;
        vertex_offset += vertex_count;
    }
    std::vector<IntrusivePointer<Node>> detached_nodes;
    for (auto const& node : nodes) {
        if (node->owner == nullptr || std::ranges::find(selection, node->owner->mesh.get(), &IntrusivePointer<MeshBase>::get) == selection.end()) {
            continue;
        }
        node->owner.reset();
        if (node->light == nullptr && node->camera_transform == nullptr) {
            detached_nodes.push_back(node);
        }
    }
    for (auto removed = true; removed && !detached_nodes.empty();) {
        removed = false;
        for (auto index = detached_nodes.size(); index-- != 0;) {
            auto const* const node = detached_nodes[index].get();
            if (has_child_node(node)) {
                continue;
            }
            auto const found = std::ranges::find(nodes, node, &IntrusivePointer<Node>::get);
            if (found != nodes.end()) {
                remove_node(static_cast<std::int32_t>(found - nodes.begin()), 0);
            }
            detached_nodes.erase(detached_nodes.begin() + static_cast<std::ptrdiff_t>(index));
            removed = true;
        }
    }
    for (auto const& mesh : selection) {
        remove_mesh_object(mesh.get());
    }
    meshes.push_back(IntrusivePointer<MeshBase>::retained(merged.get()));
    create_mesh_node(merged.get());
}

bool Model::time_range(double* minimum, double* maximum) const {
    *minimum = 0;
    *maximum = 0;
    auto valid = false;
    for (auto const& node : nodes) {
        double node_minimum;
        double node_maximum;
        if (!node->time_range(&node_minimum, &node_maximum)) {
            continue;
        }
        if (!valid) {
            *minimum = node_minimum;
            *maximum = node_maximum;
            valid = true;
            continue;
        }
        if (node_minimum < *minimum) {
            *minimum = node_minimum;
        }
        if (node_maximum > *maximum) {
            *maximum = node_maximum;
        }
    }
    return valid;
}

Mutex& shared_render_resources_mutex() {
    static Mutex mutex;
    return mutex;
}

void Model::convert_head_nodes_to_cameras(bool skip_z_rotation) {
    build_key_caches();
    auto const count = static_cast<std::int32_t>(node_count());
    for (auto remaining = count; remaining >= 1; --remaining) {
        convert_head_node(remaining - 1, skip_z_rotation);
    }
}

std::size_t Model::lightmap_count() const {
    return lightmaps.size();
}

IntrusivePointer<RefObject> Model::lightmap_reference(std::int32_t index) const {
    return lightmaps.data()[index];
}

namespace {
constexpr std::int32_t flag_bake_relative_to_parent = 0x1;

constexpr std::int32_t flag_split_shared_meshes = 0x2;

constexpr std::int32_t flag_rebuild_nodes = 0x4;
}

void Model::clone_mesh_for_node(MeshBase* mesh, Node* node, std::int32_t flags, Matrix4x3rm<float> const* pre_transform,
                                std::vector<IntrusivePointer<StandardMesh>>& new_meshes) {
    auto* const source = mesh->as_standard_mesh();
    if (source == nullptr) {
        return;
    }
    auto created = create_standard_mesh();
    source->copy_to(created.get());
    auto const vertex_count = source->vertex_count;
    created->resize_vertices(vertex_count, false);
    for (std::int32_t index = 0; index < vertex_count; ++index) {
        created->vertices[index] = source->vertices[index];
    }
    auto* const source_container = source->node_container();
    auto const triangle_total = source_container->face_count();
    created->resize_node_entries(triangle_total, 0);
    for (std::int32_t index = 0; index < triangle_total; ++index) {
        auto* const container = source->node_container();
        auto const* const entry = container->face(index);
        created->set_node_entry(index, *entry);
    }
    new_meshes.push_back(IntrusivePointer<StandardMesh>::retained(created.get()));
    node->owner->set_mesh(created.get());
    created->bake_node_transform(node, (flags & flag_bake_relative_to_parent) != 0, pre_transform);
}

void Model::bake_meshes(std::vector<IntrusivePointer<MeshBase>> const& selection, std::int32_t flags, Matrix4x3rm<float> const* pre_transform,
                        std::vector<IntrusivePointer<Node>>& used_nodes, std::vector<IntrusivePointer<StandardMesh>>& new_meshes) {
    for (auto const& selected : selection) {
        auto* const mesh = selected.get();
        used_nodes.clear();
        for (auto const& node : nodes) {
            auto const* const owner = node->owner.get();
            if (owner == nullptr || owner->mesh.get() != mesh) {
                continue;
            }
            used_nodes.push_back(node);
        }
        if (used_nodes.empty()) {
            continue;
        }
        auto const split = used_nodes.size() != 1 && (flags & flag_split_shared_meshes) != 0 && static_cast<std::int32_t>(used_nodes.size()) >= 2;
        if (split) {
            for (std::uint64_t position = 1; position != static_cast<std::uint32_t>(used_nodes.size()); ++position) {
                clone_mesh_for_node(mesh, used_nodes[position].get(), flags, pre_transform, new_meshes);
            }
        }
        mesh->bake_node_transform(used_nodes[0].get(), (flags & flag_bake_relative_to_parent) != 0, pre_transform);
    }
}

void Model::recreate_mesh_nodes(std::vector<IntrusivePointer<MeshBase>> const& selection) {
    for (auto const& selected : selection) {
        auto* const mesh = selected.get();
        for (;;) {
            auto const attached = std::ranges::find_if(nodes, [mesh](IntrusivePointer<Node> const& node) {
                return node->owner != nullptr && node->owner->mesh.get() == mesh;
            });
            if (attached == nodes.end()) {
                create_mesh_node(mesh);
                break;
            }
            (*attached)->owner.reset();
        }
    }
}

void Model::remove_unattached_nodes() {
    for (auto removed = true; removed && !nodes.empty();) {
        removed = false;
        for (auto position = nodes.size(); position-- != 0;) {
            ASSERT_VECTOR_INDEX(position, nodes.size());
            auto const* const node = nodes[position].get();
            if (node->owner != nullptr || node->light != nullptr || node->camera_transform != nullptr || has_child_node(node)) {
                continue;
            }
            remove_node(static_cast<std::int32_t>(position), 0);
            removed = true;
        }
    }
}

void Model::optimize_meshes(std::int32_t const* flags, Matrix4x3rm<float> const* pre_transform) {
    auto const selection = meshes;
    optimize_meshes(selection, flags, pre_transform);
}

void Model::optimize_meshes(std::vector<IntrusivePointer<MeshBase>> const& selection, std::int32_t const* flags,
                            Matrix4x3rm<float> const* pre_transform) {
    auto const options = *flags;
    std::vector<IntrusivePointer<Node>> used_nodes;
    std::vector<IntrusivePointer<StandardMesh>> new_meshes;
    bake_meshes(selection, options, pre_transform, used_nodes, new_meshes);
    for (auto const& mesh : new_meshes) {
        add_mesh(mesh.get());
    }
    if ((options & flag_rebuild_nodes) == 0) {
        return;
    }
    recreate_mesh_nodes(selection);
    remove_unattached_nodes();
}

namespace {
constexpr std::array<double, 8> FRAME_RATE_CANDIDATES = {23.98, 24.0, 25.0, 29.97,
                                                                    3e+01, 5e+01, 59.94, 6e+01};

template <typename Integer>
Integer saturating_truncation(double value) {
    if (value != value) {
        return 0;
    }
    if (value >= static_cast<double>(std::numeric_limits<Integer>::max())) {
        return std::numeric_limits<Integer>::max();
    }
    if (value <= static_cast<double>(std::numeric_limits<Integer>::min())) {
        return std::numeric_limits<Integer>::min();
    }
    return static_cast<Integer>(value);
}

double fractional_square(double time, double frame_rate) {
    auto const scaled = time * frame_rate;
    auto const offset = scaled < 0.0 ? -0x1.ffffffffffffcp-2 : 0.5;
    auto const rounded = static_cast<double>(saturating_truncation<std::int32_t>(scaled + offset));
    auto const difference = scaled - rounded;
    return difference * difference;
}

template <typename Key>
void accumulate_key_energy(std::vector<Key> const& keys, double frame_rate, bool* has_time, double& total) {
    for (auto const& key : keys) {
        if (key.time != 0.0) {
            *has_time = true;
        }
        total = total + fractional_square(key.time, frame_rate);
    }
}
}

double Model::keyed_time_energy(bool* has_time, double frame_rate) const {
    *has_time = false;
    if (nodes.empty()) {
        return 0.0;
    }
    double total = 0.0;
    for (auto const& node : nodes) {
        accumulate_key_energy(node->translation_keys, frame_rate, has_time, total);
        accumulate_key_energy(node->scale_keys, frame_rate, has_time, total);
        accumulate_key_energy(node->rotation_keys, frame_rate, has_time, total);
    }
    return total;
}

bool Model::estimate_frame_rate(double* frame_rate) const {
    std::array<double, FRAME_RATE_CANDIDATES.size()> energies = {};
    double smallest = 0.0;
    for (std::size_t index = 0; index < FRAME_RATE_CANDIDATES.size(); ++index) {
        auto const candidate = FRAME_RATE_CANDIDATES[index];
        bool has_time = false;
        auto const energy = keyed_time_energy(&has_time, candidate);
        if (!has_time) {
            return false;
        }
        if (energy <= 1.0e-11) {
            *frame_rate = candidate;
            return true;
        }
        energies[index] = energy;
    }
    smallest = energies[0];
    std::size_t best = 0;
    for (std::size_t index = 1; index < energies.size(); ++index) {
        if (energies[index] < smallest) {
            best = index;
            smallest = energies[index];
        }
    }
    if (!(smallest < 0.00001)) {
        return false;
    }
    *frame_rate = FRAME_RATE_CANDIDATES[best];
    return true;
}

bool Model::material_uses_texture_coordinates(Material const* material, std::int32_t texture_set) const {
    IntrusivePointer<RefObject> held;
    for (auto const& mesh : meshes) {
        auto* container = mesh->node_container();
        for (; container != nullptr; container = container->next.get()) {
            auto const count = static_cast<std::int32_t>(container->triangle_count());
            for (std::int32_t index = 0; index < count; ++index) {
                std::array<std::int32_t, 3> corners;
                container->triangle(index, corners, &held);
                if (held.get() != material) {
                    continue;
                }
                auto uses_coordinates = false;
                for (auto const corner : corners) {
                    Vertex vertex;
                    mesh->get_vertex(static_cast<std::uint32_t>(corner), &vertex);
                    if (texture_set == 0) {
                        uses_coordinates = vertex.texture_coordinates[0].x != 0 || vertex.texture_coordinates[0].y != 0;
                    } else if (texture_set == 1) {
                        uses_coordinates = vertex.texture_coordinates[1].x != 0 || vertex.texture_coordinates[1].y != 0;
                    }
                    if (uses_coordinates) {
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

IntrusivePointer<Material> Model::find_scene_material(char const* name) const {
    for (auto const& entry : materials) {
        auto* const material = static_cast<Material*>(entry.get());
        if (std::string_view(material->name) == std::string_view(name)) {
            return IntrusivePointer<Material>::retained(material);
        }
    }
    return {};
}

void Model::apply_scene_detail(std::int32_t level, char const* name) const {
    for (auto const& object : meshes) {
        object->apply_object_detail(level, name);
    }
}
}
