#pragma once

#include "engine/chunked_file.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/various_types.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
using engine::ChunkedFileChunk;

using engine::ChunkedFileChunkOwner;

struct NoLimits2CoasterChunk : ChunkedFileChunk {
    std::string name;
    std::string style;
    CoasterStyleSettings style_settings;
    engine::Vector2<double> custom_heartline_offset;
    std::uint32_t style_id = 0;
    std::uint32_t cars_per_train = 0;
    std::uint8_t operating_mode = 0;
    std::uint8_t friction_model_type = 0;
    std::uint8_t heartline_offset_source = 0;
    bool frozen = false;
    bool hide_wireframe = false;
    std::uint8_t reserved = 0;
    std::vector<std::unique_ptr<ChunkedFileChunk>> custom_tracks;
    std::vector<std::unique_ptr<ChunkedFileChunk>> special_tracks;
    std::vector<std::unique_ptr<ChunkedFileChunk>> trains;
    std::vector<std::unique_ptr<ChunkedFileChunk>> scripts;
    std::vector<std::unique_ptr<ChunkedFileChunk>> style_options;
    std::unique_ptr<ChunkedFileChunk> file_scripts;
    std::unique_ptr<ChunkedFileChunk> supports;
    std::unique_ptr<ChunkedFileChunk> custom_friction;
    std::unique_ptr<ChunkedFileChunk> extra_data;

    NoLimits2CoasterChunk();
    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
    ChunkedFileChunk* create_sub_chunk(engine::File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(engine::File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;
};
}
