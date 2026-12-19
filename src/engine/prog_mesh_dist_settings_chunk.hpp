#pragma once

#include "engine/chunked_file.hpp"

#include <cstdint>

namespace engine {
struct ProgMeshObject;

struct ProgMeshDistSettingsChunk : ChunkedFileChunk {
    ProgMeshObject* object = nullptr;

    ProgMeshDistSettingsChunk(ProgMeshObject* new_object);
    ~ProgMeshDistSettingsChunk() override;
    std::uint32_t identifier() const override;
    void write(File* file) const override;
    void read(File* file) override;
};
}
