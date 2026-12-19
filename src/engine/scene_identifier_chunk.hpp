#pragma once

#include "engine/chunked_file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/scene_node_identifiers.hpp"

#include <cstdint>
#include <map>

namespace engine {
struct SceneIdentifierChunk : ChunkedFileChunk {
    IntrusivePointer<Node> node;
    SceneNodeIdentifiers* identifiers = nullptr;

    SceneIdentifierChunk(Node* new_node, SceneNodeIdentifiers* new_identifiers);
    ~SceneIdentifierChunk() override;
    std::uint32_t identifier() const override;
    void write(File* file) const override;
    void read(File* file) override;
};
}
