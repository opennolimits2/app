#pragma once

#include "engine/gltf/gltf_vertex_map.hpp"
#include "engine/gltf/primitive_accessors.hpp"
#include "engine/gltf/value_accessor.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/node.hpp"
#include "engine/pixel_format.hpp"
#include "engine/scene_model.hpp"
#include "engine/standard_mesh.hpp"
#include "third_party/tinygltf/tinygltf.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

namespace engine {
struct GltfAsset;
struct Texture;

struct GltfTextureCacheEntry {
    std::int32_t image_index = 0;
    std::shared_ptr<Texture> texture;
    PixelFormat format = PixelFormat::none;
    TextureFlag flags = {};
};

using GltfTextureCache = std::vector<GltfTextureCacheEntry>;

using ConvertedMeshes = std::vector<IntrusivePointer<StandardMesh>>;
struct ConvertedMaterial {
    IntrusivePointer<Material> material;
    bool double_sided = false;
};

using ConvertedMaterials = std::map<std::int32_t, ConvertedMaterial>;
struct RetainedNode {
    IntrusivePointer<Node> reference;

    explicit RetainedNode(Node* shared) : reference(IntrusivePointer<Node>::retained(shared)) {}
};

using ConvertedNodes = std::map<std::int32_t, RetainedNode>;

inline bool is_valid_accessor_index(std::vector<tinygltf::Accessor> const& accessors, std::int32_t index) {
    return index >= 0 && accessors.size() > static_cast<std::uint64_t>(index);
}

void decode_gltf_indices(tinygltf::Model const* source, std::int32_t accessor_index, std::int32_t reserved_argument, std::int32_t mode,
                         gltf::PrimitiveAccessors* accessors, gltf::GltfVertexMap* map, std::vector<StandardFace>* faces,
                         ConvertedMaterial const* material, SceneLoadOptions const* options);
void convert_gltf_mesh(tinygltf::Model const* source, tinygltf::Mesh const* mesh, StandardMesh* target, ConvertedMaterials& materials,
                       SceneLoadOptions const* options);
void apply_gltf_node_transform(tinygltf::Node const* source, Node* target);
void convert_gltf_node(tinygltf::Model const* source, Node* parent, std::int32_t index, Model* target, ConvertedMeshes& meshes,
                       ConvertedNodes& nodes, bool skinned);
void convert_gltf_animation_channel(tinygltf::AnimationChannel const* channel, tinygltf::Animation const* animation,
                                    tinygltf::Model const* source, ConvertedNodes& nodes);
}
