#pragma once

#include "engine/chunked_file.hpp"
#include "engine/file.hpp"
#include "nolimits/no_limits2_support_rail_node_point_chunk.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>

namespace nolimits {
using engine::ChunkedFileChunk;

struct NoLimits2SupportPrefabParameterChunk : ChunkedFileChunk {
    NoLimits2SupportRailNodePointChunk* rail_node_point = nullptr;
    std::int32_t param_index = -1;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
