#pragma once

#include "engine/chunked_file.hpp"

#include <cstdint>

namespace engine {
struct ProgMeshObject;

struct ProgMeshDiscreteSettingsChunk : ChunkedFileChunk {
    ProgMeshObject* object = nullptr;

    ProgMeshDiscreteSettingsChunk(ProgMeshObject* new_object);
    ~ProgMeshDiscreteSettingsChunk() override;
    std::uint32_t identifier() const override;
    void write(File* file) const override;
    void read(File* file) override;
};
}
