#pragma once

#include "engine/chunked_file.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/vector.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/various_types.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
using engine::ChunkedFileChunk;

using engine::ChunkedFileChunkOwner;

struct NoLimits2SceneryChunk : ChunkedFileChunk {
    std::vector<SceneryObject> objects;
    std::vector<SceneryInstance> instances;
    std::vector<std::unique_ptr<ChunkedFileChunk>> script_parameter_chunks;
    std::vector<std::unique_ptr<ChunkedFileChunk>> additional1_instance_info_chunks;
    std::vector<std::unique_ptr<ChunkedFileChunk>> additional2_instance_info_chunks;
    std::vector<std::unique_ptr<ChunkedFileChunk>> user_texture_instance_info_chunks;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
    ChunkedFileChunk* create_sub_chunk(engine::File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(engine::File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;
};
}
