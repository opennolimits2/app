#include "engine/scene_visibility_chunk.hpp"

#include "engine/node.hpp"

#include <cstdint>

namespace engine {
SceneVisibilityChunk::SceneVisibilityChunk(Node* new_node) {
    node = IntrusivePointer<Node>::retained(new_node);
}

SceneVisibilityChunk::~SceneVisibilityChunk() = default;

void SceneVisibilityChunk::write(File* file) const {
    ChunkedFile::write_uint32(file, 0);
    ChunkedFile::write_uint32(file, 0);
}

void SceneVisibilityChunk::read(File* file) {
    ChunkedFile::read_uint32(file);
    auto count = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
    if (count >= 1) {
        for (; count != 0; --count) {
            ChunkedFile::read_uint32(file);
            ChunkedFile::read_uint32(file);
            ChunkedFile::read_bool(file);
        }
    }
    node->build_key_caches();
}
}
