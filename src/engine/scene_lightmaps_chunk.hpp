#pragma once

#include "engine/chunked_file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"

#include <cstdint>
#include <map>

namespace engine {
struct SceneLightmapsChunk : ChunkedFileChunk {
    IntrusivePointer<Model> model;

    SceneLightmapsChunk(Model* new_model);
    ~SceneLightmapsChunk() override;
    std::uint32_t identifier() const override;
    void write(File* file) const override;
    void read(File* file) override;
};
}
