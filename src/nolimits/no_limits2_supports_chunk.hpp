#pragma once

#include "engine/chunked_file.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"
#include "engine/vector.hpp"
#include "nolimits/various_types.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace nolimits {
using engine::ChunkedFileChunk;

using engine::ChunkedFileChunkOwner;

struct NoLimits2SupportsChunk : ChunkedFileChunk {
    std::unique_ptr<ChunkedFileChunk> free_nodes;
    std::unique_ptr<ChunkedFileChunk> footer_nodes;
    std::unique_ptr<ChunkedFileChunk> beams;
    std::unique_ptr<ChunkedFileChunk> prefab_table;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
    ChunkedFileChunk* create_sub_chunk(engine::File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(engine::File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;
};
}
