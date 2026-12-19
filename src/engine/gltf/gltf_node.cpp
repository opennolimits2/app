#include "engine/gltf_conversion.hpp"

#include "engine/gltf/value_accessor.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix_decomposition.hpp"
#include "engine/node.hpp"
#include "engine/text_format.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
namespace {

Vector3<float> narrowed_vector3(std::vector<double> const& values) {
    return {.x = static_cast<float>(values[0]), .y = static_cast<float>(values[1]), .z = static_cast<float>(values[2])};
}

Matrix4x4<float> narrowed_matrix(std::vector<double> const& values) {
    Matrix4x4<float> matrix;
    for (std::size_t column = 0; column < 4; ++column) {
        matrix.columns[column] = {.x = static_cast<float>(values[column * 4]),
                                  .y = static_cast<float>(values[column * 4 + 1]),
                                  .z = static_cast<float>(values[column * 4 + 2]),
                                  .w = static_cast<float>(values[column * 4 + 3])};
    }
    return matrix;
}

void attach_skin_parts(tinygltf::Model const* source, tinygltf::Skin const& skin, StandardMesh* mesh) {
    auto const inverse_index = skin.inverseBindMatrices;
    if (inverse_index < 0 || source->accessors.size() <= static_cast<std::uint64_t>(inverse_index)) {
        return;
    }
    auto const& matrix_source = source->accessors[inverse_index];
    gltf::ValueAccessor accessor(*source, matrix_source);
    std::vector<Matrix4x4<float>> matrices;
    matrices.reserve(matrix_source.count);
    for (std::uint64_t index = 0; index < matrix_source.count; ++index) {
        matrices.emplace_back();
        accessor.decode_mat4x4f(matrices.back());
    }
    if (matrices.size() >= INT32_MAX || matrices.size() != skin.joints.size()) {
        return;
    }
    if (mesh->part_count != 0 && !mesh->parts.empty()) {
        return;
    }
    auto const count = static_cast<std::int32_t>(matrices.size());
    mesh->resize_parts(count, 0);
    for (std::int32_t index = 0; index < count; ++index) {
        auto* const parts = mesh->part_count != 0 ? mesh->parts.data() : nullptr;
        auto& part = parts[index];
        format_text(part.name, "%d", skin.joints[index]);
        Matrix4x3rm<float> transform;
        convert_to_matrix4x3rm(matrices[index], transform);
        part.transform = transform;
        part.bone_index = skin.joints[index];
    }
}
}

void apply_gltf_node_transform(tinygltf::Node const* source, Node* target) {
    Vector3<float> translation;
    Quaternion<float> rotation = {.x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f};
    Vector3<float> scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    if (source->translation.size() == 3) {
        translation = narrowed_vector3(source->translation);
    }
    if (source->rotation.size() == 4) {
        rotation = {.x = static_cast<float>(source->rotation[0]),
                    .y = static_cast<float>(source->rotation[1]),
                    .z = static_cast<float>(source->rotation[2]),
                    .w = static_cast<float>(source->rotation[3])};
    }
    if (source->scale.size() == 3) {
        scale = narrowed_vector3(source->scale);
    }
    if (source->matrix.size() == 16) {
        Quaternion<float> const default_rotation = {.x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f};
        auto const matrix = narrowed_matrix(source->matrix);
        decompose_matrix4x4(matrix, rotation, scale, translation);
        if (!(rotation.x != 0.0f || rotation.y != 0.0f || rotation.z != 0.0f || rotation.w != 0.0f)) {
            rotation = default_rotation;
        }
    }
    target->resize_translation_keys(1, false);
    target->flags |= NodeFlag::translation_keys_invalid;
    target->translation_keys[0] = {.time = 0.0, .value = translation};
    target->resize_rotation_keys(1, false);
    target->flags |= NodeFlag::rotation_keys_invalid;
    auto& rotation_key = target->rotation_keys[0];
    rotation_key = {};
    rotation_key.key.set_from_rotation(rotation);
    target->resize_scale_keys(1, false);
    target->flags |= NodeFlag::scale_keys_invalid;
    target->scale_keys[0] = {.time = 0.0, .value = scale};
    target->build_key_caches();
}

void convert_gltf_node(tinygltf::Model const* source, Node* parent, std::int32_t index, Model* target, ConvertedMeshes& meshes,
                       ConvertedNodes& nodes, bool skinned) {
    if (index < 0) {
        return;
    }
    if (source->nodes.size() <= static_cast<std::uint32_t>(index)) {
        return;
    }
    if (nodes.find(index) != nodes.end()) {
        return;
    }
    auto const& node = source->nodes[index];
    IntrusivePointer<Node> created;
    auto const has_mesh = node.mesh >= 0 && source->meshes.size() > static_cast<std::uint64_t>(node.mesh);
    auto* const mesh = has_mesh ? meshes[node.mesh].get() : nullptr;
    if (mesh == nullptr) {
        created = create_node();
        target->add_node(created.get());
    } else {
        created = target->create_mesh_node(mesh);
        if (skinned && node.skin >= 0 && source->skins.size() > static_cast<std::uint64_t>(node.skin)) {
            attach_skin_parts(source, source->skins[node.skin], mesh);
        }
    }
    if (created.get() == nullptr) {
        return;
    }
    apply_gltf_node_transform(&node, created.get());
    if (parent != nullptr) {
        created->assign_parent(parent);
    }
    created->set_name(node.name);
    nodes.try_emplace(index, created.get());
    for (auto const child : node.children) {
        convert_gltf_node(source, created.get(), child, target, meshes, nodes, skinned);
    }
}
}
