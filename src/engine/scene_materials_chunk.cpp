#include "engine/scene_materials_chunk.hpp"

#include "engine/color.hpp"
#include "engine/material.hpp"
#include "engine/material_shader.hpp"
#include "engine/scene_material_chunk.hpp"
#include "engine/scene_model_chunks.hpp"

#include <cstdint>
#include <memory>

namespace engine {
SceneMaterialsChunk::SceneMaterialsChunk(Model* new_model, std::shared_ptr<MaterialIdentifiers> const& new_identifiers) : identifiers(new_identifiers) {
    model = IntrusivePointer<Model>::retained(new_model);
}

SceneMaterialsChunk::~SceneMaterialsChunk() {
    identifiers.reset();
}

std::uint32_t SceneMaterialsChunk::identifier() const {
    return 0x4d415453;
}

ChunkedFileChunk* SceneMaterialsChunk::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner* owner) const {
    if (static_cast<std::uint32_t>(model->material_count()) <= index) {
        return owner->get();
    }
    auto material = model->material_reference(static_cast<std::int32_t>(index));
    *owner = std::make_unique<SceneMaterialChunk>(static_cast<Material*>(material.get()), model.get(), identifiers);
    return owner->get();
}
}
