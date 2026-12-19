#pragma once

#include "engine/chunked_file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/scene_model_chunks.hpp"

#include <cstdint>
#include <map>

namespace engine {
struct SceneTimingChunk : ChunkedFileChunk {
    IntrusivePointer<Node> node;
    SceneKeyKind key_type = SceneKeyKind::translation;

    SceneTimingChunk(Node* new_node, SceneKeyKind new_key_type);
    ~SceneTimingChunk() override;
    std::uint32_t identifier() const override;
    void write(File* file) const override;
    void read(File* file) override;
};
}
