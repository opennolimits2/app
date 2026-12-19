#pragma once

#include "engine/chunked_file.hpp"
#include "engine/file.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>

namespace nolimits {
using engine::ChunkedFileChunk;

struct NoLimits2RollPointChunk : ChunkedFileChunk {
    double position = 0;
    double angle_in_degrees = 0;
    bool vertical = false;
    bool strict = false;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
