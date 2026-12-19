#pragma once

#include "engine/chunked_file.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/vector.hpp"
#include "nolimits/various_types.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
using engine::ChunkedFileChunk;

using engine::ChunkedFileChunkOwner;

struct NoLimits2SpecialTrackChunk : ChunkedFileChunk {
    std::string name;
    std::uint32_t special_track_type = 0;
    engine::Vector3<double> placement_position;
    engine::Vector3<double> placement_rotation;
    float switch_time = 0;
    bool locked = false;
    std::vector<std::uint32_t> socket_connections;
    std::vector<std::uint32_t> plug_connections;
    std::unique_ptr<ChunkedFileChunk> transfer_table;
    std::unique_ptr<ChunkedFileChunk> tilt_track;
    std::unique_ptr<ChunkedFileChunk> switch_track;
    std::vector<std::unique_ptr<ChunkedFileChunk>> branch_segment_chunks;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
    ChunkedFileChunk* create_sub_chunk(engine::File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(engine::File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;
};
}
