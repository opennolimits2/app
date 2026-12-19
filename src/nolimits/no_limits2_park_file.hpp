#pragma once

#include "engine/chunked_file.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/vector.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/version_number.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
using engine::ChunkedFileChunk;

using engine::ChunkedFileChunkOwner;

struct NoLimits2ParkFile : engine::ChunkedFile {
    VersionNumber version;
    std::unique_ptr<ChunkedFileChunk> info;
    std::unique_ptr<ChunkedFileChunk> used_packs;
    std::vector<std::unique_ptr<ChunkedFileChunk>> overlays;
    std::vector<std::unique_ptr<ChunkedFileChunk>> coasters;
    std::unique_ptr<ChunkedFileChunk> terrain;
    std::unique_ptr<ChunkedFileChunk> scenery;
    std::unique_ptr<ChunkedFileChunk> path_string_table;
    std::vector<std::unique_ptr<ChunkedFileChunk>> paths;
    bool info_only = false;

    explicit NoLimits2ParkFile(bool only_info);
    static std::unique_ptr<ChunkedFileChunk> create_chunk(ChunkClass chunk_class);
    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
    ChunkedFileChunk* create_sub_chunk(engine::File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(engine::File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;
    void read_finished(engine::File* file) override;
};
}
