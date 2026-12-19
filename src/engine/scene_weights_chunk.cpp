#include "engine/scene_weights_chunk.hpp"

#include "engine/scene_model_chunks.hpp"
#include "engine/standard_mesh.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
namespace {
constexpr std::uint32_t MAXIMUM_INFLUENCES = 4;
}

SceneWeightsChunk::SceneWeightsChunk(StandardMesh* new_mesh) {
    mesh = IntrusivePointer<StandardMesh>::retained(new_mesh);
}

SceneWeightsChunk::~SceneWeightsChunk() = default;

void SceneWeightsChunk::write(File* file) const {
    auto const count = static_cast<std::uint32_t>(mesh->skinning_weight_count);
    if (count == 0) {
        ChunkedFile::write_uint32(file, count);
        return;
    }
    auto* const weights = mesh->skinning_weights.data();
    ChunkedFile::write_uint32(file, count);
    if (static_cast<std::int32_t>(count) < 1) {
        return;
    }
    for (std::uint64_t position = 0; position != count; ++position) {
        auto const& skinning = weights[position];
        auto const influence_count = skinning.influence_count();
        ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(influence_count));
        for (std::int32_t influence = 0; influence < influence_count; ++influence) {
            ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(skinning.influences[static_cast<std::size_t>(influence)].bone));
            ChunkedFile::write_float(file, skinning.influences[static_cast<std::size_t>(influence)].weight);
        }
    }
}

void SceneWeightsChunk::read(File* file) {
    auto const count = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
    if (count != mesh->get_vertex_count()) {
        ChunkedFile::throw_invalid_data("invalid weight map entry count");
    }
    mesh->resize_skinning_weights(count, 0);
    auto* const weights = mesh->skinning_weight_count != 0 ? mesh->skinning_weights.data() : nullptr;
    if (count < 1) {
        return;
    }
    for (std::int32_t position = 0; position != count; ++position) {
        auto const influence_total = ChunkedFile::read_uint32(file);
        if (static_cast<std::int32_t>(influence_total) < 0) {
            ChunkedFile::throw_invalid_data("invalid bone count");
        }
        auto const stored = std::min(influence_total, MAXIMUM_INFLUENCES);
        if (stored != 0) {
            auto& skinning = weights[position];
            for (std::uint32_t influence = 0; influence != stored; ++influence) {
                auto const bone = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
                skinning.influences[influence].bone = bone;
                if (bone < 0) {
                    ChunkedFile::throw_invalid_data("invalid bone index");
                }
                skinning.influences[influence].weight = static_cast<float>(static_cast<std::int32_t>(ChunkedFile::read_uint32(file)));
            }
        }
        if (static_cast<std::int32_t>(stored) >= static_cast<std::int32_t>(influence_total)) {
            continue;
        }
        for (auto remaining = influence_total - stored; remaining != 0; --remaining) {
            ChunkedFile::read_uint32(file);
            ChunkedFile::read_float(file);
        }
    }
}
}
