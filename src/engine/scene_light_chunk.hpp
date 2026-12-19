#pragma once

#include "engine/chunked_file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"

#include <cstdint>
#include <map>

namespace engine {
struct SceneLightChunk : ChunkedFileChunk {
    IntrusivePointer<Model> model;
    IntrusivePointer<Node> node;

    SceneLightChunk(Model* new_model, Node* new_node);
    ~SceneLightChunk() override;
    std::uint32_t identifier() const override;
    void write(File* file) const override;
    void read(File* file) override;

private:
    static void write_light_color(File* file, std::uint32_t color);
    static void read_light_color(File* file, std::uint32_t& color);
};
}
