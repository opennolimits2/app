#pragma once

#include "engine/chunked_file.hpp"

#include <cstdint>

namespace engine {
struct ProgMeshObject;

struct ProgMeshesChunk : ChunkedFileChunk {
    JobState* job_state = nullptr;
    ProgMeshObject* object = nullptr;

    ProgMeshesChunk(JobState* new_job_state, ProgMeshObject* new_object);
    ~ProgMeshesChunk() override;
    std::uint32_t identifier() const override;
    ChunkedFileChunk* create_sub_chunk(File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;
};
}
