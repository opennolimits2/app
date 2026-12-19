#pragma once

#include "engine/chunked_file.hpp"
#include "engine/file.hpp"
#include "nolimits/no_limits2_base_transfer_track_chunk.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>

namespace nolimits {
struct NoLimits2TransferTableChunk : NoLimits2BaseTransferTrackChunk {
    double table_length = 0;
    double lane_spacing = 0;
    std::uint32_t default_track_index = 0;
    bool display_structure = false;
    bool reserved = false;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
