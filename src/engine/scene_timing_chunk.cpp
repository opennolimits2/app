#include "engine/scene_timing_chunk.hpp"

#include "engine/node.hpp"
#include "engine/scene_model_chunks.hpp"

#include <cstdint>

namespace engine {
SceneTimingChunk::SceneTimingChunk(Node* new_node, SceneKeyKind new_key_type) {
    node = IntrusivePointer<Node>::retained(new_node);
    key_type = new_key_type;
}

SceneTimingChunk::~SceneTimingChunk() = default;

void SceneTimingChunk::write(File* file) const {
    ChunkedFile::write_uint32(file, 0);
    std::uint64_t count = 0;
    if (key_type == SceneKeyKind::translation) {
        count = node->translation_keys.size();
    } else if (key_type == SceneKeyKind::rotation) {
        count = node->rotation_keys.size();
    } else if (key_type == SceneKeyKind::scale) {
        count = node->scale_keys.size();
    } else {
        ChunkedFile::write_uint32(file, 0);
        return;
    }
    ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(count));
    if (static_cast<std::int32_t>(count) < 1) {
        return;
    }
    auto const entries = static_cast<std::uint64_t>(static_cast<std::uint32_t>(count));
    for (std::uint64_t position = 0; position != entries; ++position) {
        float tension = 0;
        float continuity = 0;
        float bias = 0;
        if (key_type == SceneKeyKind::scale) {
            auto const& key = node->scale_keys[position];
            tension = key.tension;
            continuity = key.continuity;
            bias = key.bias;
        } else if (key_type == SceneKeyKind::rotation) {
            auto const& key = node->rotation_keys[position];
            tension = key.tension;
            continuity = key.continuity;
            bias = key.bias;
        } else if (key_type == SceneKeyKind::translation) {
            auto const& key = node->translation_keys[position];
            tension = key.tension;
            continuity = key.continuity;
            bias = key.bias;
        }
        ChunkedFile::write_float(file, tension);
        ChunkedFile::write_float(file, continuity);
        ChunkedFile::write_float(file, bias);
        ChunkedFile::write_uint32(file, 0);
        ChunkedFile::write_uint32(file, 0);
        ChunkedFile::write_uint32(file, 0);
    }
}

void SceneTimingChunk::read(File* file) {
    ChunkedFile::read_uint32(file);
    auto const count = ChunkedFile::read_uint32(file);
    bool stored = false;
    if (key_type == SceneKeyKind::scale) {
        stored = count == static_cast<std::uint32_t>(node->scale_keys.size()) && has_flag(node->flags, NodeFlag::hermite_scale);
    } else if (key_type == SceneKeyKind::rotation) {
        stored = count == static_cast<std::uint32_t>(node->rotation_keys.size()) && has_flag(node->flags, NodeFlag::squad_rotation);
    } else if (key_type == SceneKeyKind::translation) {
        stored = count == static_cast<std::uint32_t>(node->translation_keys.size()) && has_flag(node->flags, NodeFlag::hermite_translation);
    }
    if (static_cast<std::int32_t>(count) < 1) {
        node->build_key_caches();
        return;
    }
    for (std::uint64_t position = 0; position != count; ++position) {
        auto const tension = ChunkedFile::read_float(file);
        auto const continuity = ChunkedFile::read_float(file);
        auto const bias = ChunkedFile::read_float(file);
        ChunkedFile::read_uint32(file);
        ChunkedFile::read_uint32(file);
        ChunkedFile::read_uint32(file);
        if (!stored) {
            continue;
        }
        if (key_type == SceneKeyKind::translation) {
            node->flags |= NodeFlag::translation_keys_invalid;
            auto& key = node->translation_keys[position];
            key.tension = tension;
            key.continuity = continuity;
            key.bias = bias;
        } else if (key_type == SceneKeyKind::rotation) {
            node->flags |= NodeFlag::rotation_keys_invalid;
            auto& key = node->rotation_keys[position];
            key.tension = tension;
            key.continuity = continuity;
            key.bias = bias;
        } else if (key_type == SceneKeyKind::scale) {
            node->flags |= NodeFlag::scale_keys_invalid;
            auto& key = node->scale_keys[position];
            key.tension = tension;
            key.continuity = continuity;
            key.bias = bias;
        }
    }
    node->build_key_caches();
}
}
