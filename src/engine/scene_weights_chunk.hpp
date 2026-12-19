#pragma once

#include "engine/chunked_file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"

#include <cstdint>
#include <map>

namespace engine {
struct SceneWeightsChunk : ChunkedFileChunk {
    IntrusivePointer<StandardMesh> mesh;

    SceneWeightsChunk(StandardMesh* new_mesh);
    ~SceneWeightsChunk() override;
    std::uint32_t identifier() const override;
    void write(File* file) const override;
    void read(File* file) override;
};
}
