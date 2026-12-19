#pragma once

#include "engine/chunked_file.hpp"
#include "engine/file.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
struct NoLimits2TerrainUserLayerData : engine::ChunkedFileChunk {
    struct Vertex {
        std::uint16_t x = 0;
        std::uint16_t z = 0;
    };

    std::uint32_t layer_index = UINT32_MAX;
    std::vector<Vertex> vertices;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
