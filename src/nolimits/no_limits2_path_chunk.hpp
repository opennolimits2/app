#pragma once

#include "engine/chunked_file.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"
#include "engine/vector.hpp"
#include "nolimits/path_data.hpp"
#include "nolimits/various_types.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace nolimits {
using engine::ChunkedFileChunk;

struct NoLimits2PathChunk : ChunkedFileChunk {
    std::unique_ptr<PathData> data;
    std::uint32_t curb_string_index = 0;
    std::uint32_t path_string_index = 0;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
