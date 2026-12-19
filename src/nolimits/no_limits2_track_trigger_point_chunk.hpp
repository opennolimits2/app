#pragma once

#include "engine/chunked_file.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"
#include "engine/vector.hpp"
#include "nolimits/various_types.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace nolimits {
using engine::ChunkedFileChunk;

struct NoLimits2TrackTriggerPointChunk : ChunkedFileChunk {
    double position = 0;
    std::string name;
    std::uint32_t trigger_type = 0;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
