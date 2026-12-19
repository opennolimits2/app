#pragma once

#include "engine/chunked_file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/scene_node_identifiers.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

namespace engine {

struct File;
struct Material;
struct StandardMesh;

struct MaterialIdentifiers {
    std::map<IntrusivePointer<RefObject>, std::uint32_t, AddressOrder<RefObject>> lightmap_by_material;

    MaterialIdentifiers() = default;
    MaterialIdentifiers(MaterialIdentifiers const&) = delete;
    MaterialIdentifiers& operator=(MaterialIdentifiers const&) = delete;
};

enum class SceneNodeKind {
    camera,
    light,
    mesh,
    helper,
};

enum class SceneKeyKind : std::uint32_t {
    translation = 0,
    rotation = 1,
    scale = 2,
};

template <SceneNodeKind kind>
struct SceneNodeChunk : ChunkedFileChunk {
    IntrusivePointer<Model> model;
    IntrusivePointer<Node> node;
    SceneNodeIdentifiers* identifiers = nullptr;

    SceneNodeChunk(Model* new_model, Node* new_node, SceneNodeIdentifiers* new_identifiers);
    ~SceneNodeChunk() override;
    std::uint32_t identifier() const override;
    void write(File* file) const override;
    void read(File* file) override;
    ChunkedFileChunk* create_sub_chunk(File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;
};

template <SceneKeyKind kind>
struct SceneKeyChunk : ChunkedFileChunk {
    IntrusivePointer<Node> node;

    SceneKeyChunk(Node* new_node);
    ~SceneKeyChunk() override;
    std::uint32_t identifier() const override;
    void write(File* file) const override;
    void read(File* file) override;
    ChunkedFileChunk* create_sub_chunk(File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;

private:
    static std::int32_t rounded_milliseconds(double seconds);
};

constexpr std::uint32_t CAMERA_IDENTIFIER = 0x43414d52;
constexpr std::uint32_t LIGHT_IDENTIFIER = 0x4c474854;
constexpr std::uint32_t MESHES_IDENTIFIER = 0x4d534853;
constexpr std::uint32_t LIGHTMAPS_IDENTIFIER = 0x4c4d4150;

}
