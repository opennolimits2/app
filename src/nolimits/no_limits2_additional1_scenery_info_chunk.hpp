#pragma once

#include "engine/chunked_file.hpp"
#include "engine/file.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>

namespace nolimits {
using engine::ChunkedFileChunk;

struct NoLimits2Additional1SceneryInfoChunk : ChunkedFileChunk {
    std::uint32_t instance_index = 0;
    std::uint32_t reserved_value = 0;
    bool hidden = false;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
