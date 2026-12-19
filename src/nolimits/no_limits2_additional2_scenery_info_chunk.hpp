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

using engine::PackedColor;

struct NoLimits2Additional2SceneryInfoChunk : ChunkedFileChunk {
    std::uint32_t instance_index = 0;
    std::array<PackedColor, 8> colors;
    std::array<bool, 8> colors_enabled;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
