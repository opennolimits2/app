#pragma once

#include "engine/chunked_file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/scene_node_identifiers.hpp"

#include <cstdint>
#include <map>
#include <vector>

namespace engine {
struct SceneNodesChunk : ChunkedFileChunk {
    IntrusivePointer<Model> model;
    std::uint64_t camera_cursor = 0;
    std::uint64_t light_cursor = 0;
    SceneNodeIdentifiers identifiers;
    std::vector<IntrusivePointer<Node>> camera_nodes;
    std::vector<IntrusivePointer<Node>> light_nodes;
    std::vector<IntrusivePointer<Node>> helper_nodes;
    std::vector<IntrusivePointer<Node>> mesh_nodes;

    SceneNodesChunk(Model* new_model, std::uint32_t collect_nodes);
    ~SceneNodesChunk() override;
    std::uint32_t identifier() const override;
    ChunkedFileChunk* create_sub_chunk(File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;
    void read_finished(File* file) override;
};
}
