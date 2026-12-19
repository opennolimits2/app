#include "nolimits/no_limits2_beam_chunk.hpp"

#include "nolimits/beam_node.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2BeamChunk::identifier() const {
    return chunk_identifier("BEAM");
}

void NoLimits2BeamChunk::write(File* file) const {
    ChunkedFile::write_padding(file, 8);
    auto const count = checked_count(beams.size(), INT32_MAX);
    ChunkedFile::write_uint32(file, count);
    for (std::size_t index = 0; index < count; ++index) {
        auto const& beam = beams[index];
        beam.start.write(file);
        beam.end.write(file);
        ChunkedFile::write_uint32(file, beam.beam_type);
        ChunkedFile::write_uint32(file, beam.flags);
        ChunkedFile::write_float(file, beam.size.x);
        ChunkedFile::write_float(file, beam.size.y);
        ChunkedFile::write_float(file, beam.roll);
        ChunkedFile::write_color(file, beam.color);
        ChunkedFile::write_float(file, beam.start_extension);
        ChunkedFile::write_float(file, beam.end_extension);
        ChunkedFile::write_float(file, beam.offset_x);
        ChunkedFile::write_float(file, beam.start_height_offset);
        ChunkedFile::write_float(file, beam.end_height_offset);
        ChunkedFile::write_padding(file, 0xd);
        auto const marker_count = checked_count(beam.markers.size(), INT32_MAX);
        ChunkedFile::write_uint32(file, marker_count);
        for (std::uint32_t marker_index = 0; marker_index < marker_count; ++marker_index) {
            auto const& marker = beam.markers[marker_index];
            ChunkedFile::write_float(file, marker.position);
            ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(marker.type));
            ChunkedFile::write_padding(file, 0xb);
        }
    }
    ChunkedFile::write_padding(file, 8);
}
}
