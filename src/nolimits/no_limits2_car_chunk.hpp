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

struct NoLimits2CarChunk : ChunkedFileChunk {
    std::uint32_t car_index = 0;
    std::unique_ptr<ChunkedFileChunk> individual_car_setup;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
    ChunkedFileChunk* create_sub_chunk(engine::File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(engine::File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;
};
}
