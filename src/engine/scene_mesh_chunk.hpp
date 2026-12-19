#pragma once

#include "engine/chunked_file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"

#include <cstdint>
#include <map>

namespace engine {
struct SceneMeshChunk : ChunkedFileChunk {
    IntrusivePointer<Model> model;
    IntrusivePointer<StandardMesh> mesh;

    SceneMeshChunk(Model* new_model, StandardMesh* new_mesh);
    ~SceneMeshChunk() override;
    std::uint32_t identifier() const override;
    void write(File* file) const override;
    void read(File* file) override;
    ChunkedFileChunk* create_sub_chunk(File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;
};
}
