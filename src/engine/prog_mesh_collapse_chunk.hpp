#pragma once

#include "engine/chunked_file.hpp"

#include <cstdint>

namespace engine {
struct ProgMeshObject;

struct ProgMeshCollapseChunk : ChunkedFileChunk {
    ProgMeshObject* object = nullptr;

    ProgMeshCollapseChunk(ProgMeshObject* new_object);
    ~ProgMeshCollapseChunk() override;
    std::uint32_t identifier() const override;
    void write(File* file) const override;
    void read(File* file) override;
};
}
