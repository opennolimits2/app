#include "engine/scene_material_chunk.hpp"

#include "engine/color.hpp"
#include "engine/material.hpp"
#include "engine/material_shader.hpp"
#include "engine/scene_materials_chunk.hpp"
#include "engine/scene_model_chunks.hpp"

#include <cstdint>
#include <memory>

namespace engine {
namespace {
constexpr std::uint32_t MATERIAL_IDENTIFIER = 0x4d41544c;
}

ChunkedFileChunk* SceneMaterialsChunk::create_sub_chunk(File*, std::uint32_t identifier, std::uint32_t, ChunkedFileChunkOwner* owner) {
    if (identifier != MATERIAL_IDENTIFIER) {
        return owner->get();
    }
    auto material = Material::create();
    model->add_material(material.get(), true);
    *owner = std::make_unique<SceneMaterialChunk>(material.get(), model.get(), identifiers);
    return owner->get();
}

std::uint32_t SceneMaterialChunk::identifier() const {
    return MATERIAL_IDENTIFIER;
}
}
