#pragma once

#include "engine/chunked_file.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
using engine::ChunkedFileChunk;

struct NoLimits2BeamChunk : ChunkedFileChunk {
    std::vector<Beam> beams;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
