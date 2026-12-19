#pragma once

#include "engine/chunked_file.hpp"

#include <cstdint>

namespace engine {
struct ProgMeshGroup;
struct ProgMeshObject;

struct ProgMeshSubObjectChunk : ChunkedFileChunk {
    JobState* job_state = nullptr;
    ProgMeshObject* object = nullptr;
    ProgMeshGroup* group = nullptr;

    ProgMeshSubObjectChunk(JobState* new_job_state, ProgMeshObject* new_object, ProgMeshGroup* new_group);
    ~ProgMeshSubObjectChunk() override;
    std::uint32_t identifier() const override;
    void write(File* file) const override;
    void read(File* file) override;
};
}
