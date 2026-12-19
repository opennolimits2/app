#pragma once

#include "engine/chunked_file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"

#include <cstdint>
#include <map>

namespace engine {
struct SceneCameraChunk : ChunkedFileChunk {
    IntrusivePointer<Model> model;
    IntrusivePointer<Node> node;

    SceneCameraChunk(Model* new_model, Node* new_node);
    ~SceneCameraChunk() override;
    std::uint32_t identifier() const override;
    void write(File* file) const override;
    void read(File* file) override;
};
}
