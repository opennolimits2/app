#pragma once

#include "engine/chunked_file.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"
#include "engine/vector.hpp"
#include "nolimits/various_types.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
using engine::ChunkedFileChunk;

using engine::ChunkedFileChunkOwner;

using engine::PackedColor;

struct NoLimits2SupportRailNodePointChunk : ChunkedFileChunk {
    double position = 0;
    double size = 0;
    std::uint32_t flags = 0;
    PackedColor color;
    std::uint32_t prefab_type = 0;
    std::uint32_t one_based_prefab_index = 0;
    std::array<double, 3> prefab_parameters;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
    ChunkedFileChunk* create_sub_chunk(engine::File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(engine::File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;
};
}
