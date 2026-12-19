#pragma once

#include "engine/chunked_file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"

#include <cstdint>
#include <map>

namespace engine {
struct SceneMeshesChunk : ChunkedFileChunk {
    IntrusivePointer<Model> model;

    SceneMeshesChunk(Model* new_model);
    ~SceneMeshesChunk() override;
    std::uint32_t identifier() const override;
    ChunkedFileChunk* create_sub_chunk(File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;
};
}
