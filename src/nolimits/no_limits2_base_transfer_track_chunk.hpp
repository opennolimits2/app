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

struct NoLimits2BaseTransferTrackChunk : ChunkedFileChunk {
    std::unique_ptr<ChunkedFileChunk> section;

    ChunkedFileChunk* sub_chunk(engine::File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;
    ChunkedFileChunk* create_sub_chunk(engine::File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
};
}
