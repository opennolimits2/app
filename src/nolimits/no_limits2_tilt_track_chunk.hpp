#pragma once

#include "engine/chunked_file.hpp"
#include "engine/file.hpp"
#include "nolimits/no_limits2_base_transfer_track_chunk.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>

namespace nolimits {
struct NoLimits2TiltTrackChunk : NoLimits2BaseTransferTrackChunk {
    double drop_angle = 0;
    double table_length = 0;
    float wait_before_drop = 0;
    float wait_after_drop = 0;
    bool display_structure = false;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
