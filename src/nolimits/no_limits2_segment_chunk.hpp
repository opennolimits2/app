#pragma once

#include "engine/chunked_file.hpp"
#include "engine/file.hpp"
#include "nolimits/section.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>

namespace nolimits {
using engine::ChunkedFileChunk;

struct NoLimits2SegmentChunk : ChunkedFileChunk {
    SegmentSettings settings;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
