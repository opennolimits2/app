#pragma once

#include "engine/chunked_file.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
using engine::ChunkedFileChunk;

using engine::FilePath;

struct NoLimits2SupportsPrefabTableChunk : ChunkedFileChunk {
    std::vector<FilePath> prefabs;

    std::uint32_t add_prefab(FilePath const& path);

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
