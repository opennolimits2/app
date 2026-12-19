#pragma once

#include "engine/chunked_file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/scene_model_chunks.hpp"

#include <cstdint>
#include <map>
#include <memory>

namespace engine {
struct SceneMaterialsChunk : ChunkedFileChunk {
    IntrusivePointer<Model> model;
    std::shared_ptr<MaterialIdentifiers> identifiers;

    SceneMaterialsChunk(Model* new_model, std::shared_ptr<MaterialIdentifiers> const& new_identifiers);
    ~SceneMaterialsChunk() override;
    std::uint32_t identifier() const override;
    ChunkedFileChunk* create_sub_chunk(File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;
};
}
