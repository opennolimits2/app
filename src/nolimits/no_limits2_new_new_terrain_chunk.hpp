#pragma once

#include "engine/chunked_file.hpp"
#include "engine/file.hpp"
#include "nolimits/no_limits2_terrain_chunk.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>

namespace nolimits {
struct NoLimits2NewNewTerrainChunk : NoLimits2TerrainChunk {
    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
    ChunkedFileChunk* create_sub_chunk(engine::File* file, std::uint32_t sub_identifier, std::uint32_t size, engine::ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(engine::File* file, std::uint32_t index, engine::ChunkedFileChunkOwner* owner) const override;

private:
    static std::uint32_t terrain_shared_value_index(std::uint32_t index, std::uint32_t version, std::uint32_t fallback);
};
}
