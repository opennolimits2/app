#pragma once

#include "engine/chunked_file.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "nolimits/used_pack.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
using engine::ChunkedFileChunk;

struct NoLimits2UsedPacksChunk : ChunkedFileChunk {
    std::vector<UsedPack> packs;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
