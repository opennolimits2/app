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

struct NoLimits2CustomTrackChunk : ChunkedFileChunk {
    double start_roll_angle_in_degrees = 0;
    double end_roll_angle_in_degrees = 0;
    bool closed_circuit = false;
    bool start_roll_vertical = false;
    bool end_roll_vertical = false;
    std::vector<CustomTrackVertex> vertices;
    std::vector<std::unique_ptr<ChunkedFileChunk>> roll_point_chunks;
    std::vector<std::unique_ptr<ChunkedFileChunk>> separator_chunks;
    std::vector<std::unique_ptr<ChunkedFileChunk>> four_d_parameter_chunks;
    std::vector<std::unique_ptr<ChunkedFileChunk>> track_trigger_chunks;
    std::vector<std::unique_ptr<ChunkedFileChunk>> support_rail_node_chunks;
    std::unique_ptr<ChunkedFileChunk> segment;
    std::unique_ptr<ChunkedFileChunk> section;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
    ChunkedFileChunk* create_sub_chunk(engine::File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(engine::File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;
};
}
