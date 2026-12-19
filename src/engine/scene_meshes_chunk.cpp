#include "engine/scene_meshes_chunk.hpp"

#include "engine/scene_mesh_chunk.hpp"
#include "engine/scene_model_chunks.hpp"
#include "engine/standard_mesh.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>

namespace engine {
SceneMeshesChunk::SceneMeshesChunk(Model* new_model) {
    model = IntrusivePointer<Model>::retained(new_model);
}

SceneMeshesChunk::~SceneMeshesChunk() = default;

std::uint32_t SceneMeshesChunk::identifier() const {
    return MESHES_IDENTIFIER;
}

ChunkedFileChunk* SceneMeshesChunk::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner* owner) const {
    auto const count = static_cast<std::int32_t>(model->mesh_count());
    if (count < 1) {
        return nullptr;
    }
    std::uint32_t standard_mesh_index = 0;
    ChunkedFileChunk* found = nullptr;
    for (std::int32_t position = 0; position != count; ++position) {
        auto reference = model->mesh_reference(position);
        auto* const standard = reference->as_standard_mesh();
        if (standard == nullptr) {
            continue;
        }
        if (standard_mesh_index != index) {
            ++standard_mesh_index;
            continue;
        }
        *owner = std::make_unique<SceneMeshChunk>(model.get(), standard);
        found = owner->get();
        break;
    }
    return found;
}
}
