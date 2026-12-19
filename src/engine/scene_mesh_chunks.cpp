#include "engine/scene_mesh_chunk.hpp"

#include "engine/scene_meshes_chunk.hpp"
#include "engine/scene_model_chunks.hpp"
#include "engine/scene_weights_chunk.hpp"
#include "engine/standard_mesh.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>

namespace engine {
namespace {
constexpr std::uint32_t MESH_IDENTIFIER = 0x4d455348;
constexpr std::uint32_t WEIGHTS_IDENTIFIER = 0x57454947;
}

ChunkedFileChunk* SceneMeshesChunk::create_sub_chunk(File*, std::uint32_t identifier, std::uint32_t, ChunkedFileChunkOwner* owner) {
    if (identifier != MESH_IDENTIFIER) {
        return owner->get();
    }
    auto mesh = create_standard_mesh();
    model->add_mesh(mesh.get());
    *owner = std::make_unique<SceneMeshChunk>(model.get(), mesh.get());
    return owner->get();
}

std::uint32_t SceneMeshChunk::identifier() const {
    return MESH_IDENTIFIER;
}

ChunkedFileChunk* SceneMeshChunk::create_sub_chunk(File*, std::uint32_t identifier, std::uint32_t, ChunkedFileChunkOwner* owner) {
    if (identifier != WEIGHTS_IDENTIFIER || mesh == nullptr || mesh->skinning_weight_count != 0) {
        return owner->get();
    }
    *owner = std::make_unique<SceneWeightsChunk>(mesh.get());
    return owner->get();
}

std::uint32_t SceneWeightsChunk::identifier() const {
    return WEIGHTS_IDENTIFIER;
}

}
