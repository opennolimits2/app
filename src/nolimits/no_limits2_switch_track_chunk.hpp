#pragma once

#include "engine/chunked_file.hpp"
#include "engine/file.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>

namespace nolimits {
using engine::ChunkedFileChunk;

struct NoLimits2SwitchTrackChunk : ChunkedFileChunk {
    std::uint32_t default_track_index = 0;
    std::uint32_t mirrored = 0;
    std::uint32_t motion = 0;
    bool display_structure = false;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
