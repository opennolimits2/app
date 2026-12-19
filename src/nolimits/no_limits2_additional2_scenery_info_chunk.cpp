#include "nolimits/no_limits2_additional2_scenery_info_chunk.hpp"

#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2Additional2SceneryInfoChunk::identifier() const {
    return chunk_identifier("SCAJ");
}

void NoLimits2Additional2SceneryInfoChunk::write(File* file) const {
    ChunkedFile::write_uint32(file, instance_index);
    for (std::size_t index = 0; index < colors.size(); ++index) {
        ChunkedFile::write_bool(file, colors_enabled[index]);
        ChunkedFile::write_color(file, colors[index]);
    }
    ChunkedFile::write_padding(file, 0x80);
}

void NoLimits2Additional2SceneryInfoChunk::read(File* file) {
    instance_index = ChunkedFile::read_uint32(file);
    for (std::size_t index = 0; index < colors.size(); ++index) {
        colors_enabled[index] = ChunkedFile::read_bool(file);
        colors[index] = ChunkedFile::read_color(file);
    }
    ChunkedFile::skip(file, 0x80);
}
}
