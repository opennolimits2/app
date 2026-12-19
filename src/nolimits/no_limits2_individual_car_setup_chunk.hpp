#pragma once

#include "engine/chunked_file.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/vector.hpp"
#include "nolimits/individual_car_entry.hpp"
#include "nolimits/style_colors.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
using engine::ChunkedFileChunk;

using engine::FilePath;

using engine::PackedColor;

struct NoLimits2IndividualCarSetupChunk : ChunkedFileChunk {
    FilePath path;
    std::vector<IndividualCarEntry> entries;
    StyleColors colors;
    std::unique_ptr<ChunkedFileChunk> extended;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
    ChunkedFileChunk* create_sub_chunk(engine::File* file, std::uint32_t sub_identifier, std::uint32_t size, engine::ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(engine::File* file, std::uint32_t index, engine::ChunkedFileChunkOwner* owner) const override;
    void attach_extended();
    void apply_extended();
};
}
