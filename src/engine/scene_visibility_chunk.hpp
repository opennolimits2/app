#pragma once

#include "engine/chunked_file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"

#include <cstdint>
#include <map>

namespace engine {
struct SceneVisibilityChunk : ChunkedFileChunk {
    IntrusivePointer<Node> node;

    SceneVisibilityChunk(Node* new_node);
    ~SceneVisibilityChunk() override;
    std::uint32_t identifier() const override;
    void write(File* file) const override;
    void read(File* file) override;
};
}
