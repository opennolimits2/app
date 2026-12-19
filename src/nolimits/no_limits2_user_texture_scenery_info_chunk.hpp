#pragma once

#include "engine/chunked_file.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>

namespace nolimits {
using engine::ChunkedFileChunk;

using engine::FilePath;

struct NoLimits2UserTextureSceneryInfoChunk : ChunkedFileChunk {
    std::uint32_t instance_index = 0;
    std::uint32_t texture_slot = 0;
    FilePath texture;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
