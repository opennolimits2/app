#pragma once

#include "engine/chunked_file.hpp"

#include <cstdint>

namespace engine {

struct JobState;
struct ProgMeshCheckSceneCallback;
struct ProgMeshObject;

struct ProgMeshFile : ChunkedFile {
    JobState* job_state = nullptr;
    ProgMeshObject* object = nullptr;
    ProgMeshCheckSceneCallback* callback = nullptr;

    ProgMeshFile(JobState* new_job_state, ProgMeshObject* new_object, ProgMeshCheckSceneCallback* new_callback);
    std::uint32_t identifier() const override;
    void write(File* file) const override;
    void read(File* file) override;
    ChunkedFileChunk* create_sub_chunk(File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;
    void read_finished(File* file) override;

private:
    ChunkedFileChunkOwner create_scene_chunk() const;
    ChunkedFileChunkOwner create_meshes_chunk() const;
    ChunkedFileChunkOwner create_collapse_chunk() const;
    ChunkedFileChunkOwner create_distance_settings_chunk() const;
    ChunkedFileChunkOwner create_discrete_settings_chunk() const;
};


}
