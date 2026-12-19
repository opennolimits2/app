#include "nolimits/no_limits2_custom_track_chunk.hpp"

#include "nolimits/no_limits2_four_d_parameter_point_chunk.hpp"
#include "nolimits/no_limits2_roll_point_chunk.hpp"
#include "nolimits/no_limits2_section_chunk.hpp"
#include "nolimits/no_limits2_segment_chunk.hpp"
#include "nolimits/no_limits2_separator_point_chunk.hpp"
#include "nolimits/no_limits2_support_rail_node_point_chunk.hpp"
#include "nolimits/no_limits2_track_trigger_point_chunk.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2CustomTrackChunk::identifier() const {
    return chunk_identifier("CUTK");
}

void NoLimits2CustomTrackChunk::write(File* file) const {
    ChunkedFile::write_bool(file, closed_circuit);
    ChunkedFile::write_double(file, start_roll_angle_in_degrees);
    ChunkedFile::write_bool(file, start_roll_vertical);
    ChunkedFile::write_double(file, end_roll_angle_in_degrees);
    ChunkedFile::write_bool(file, end_roll_vertical);
    ChunkedFile::write_padding(file, 0x35);
    auto const count = checked_count(vertices.size(), INT32_MAX);
    ChunkedFile::write_uint32(file, count);
    for (std::uint32_t index = 0; index < count; ++index) {
        auto const& vertex = vertices[index];
        ChunkedFile::write_double(file, vertex.position.x);
        ChunkedFile::write_double(file, vertex.position.y);
        ChunkedFile::write_double(file, vertex.position.z);
        ChunkedFile::write_double(file, vertex.position.w);
        ChunkedFile::write_bool(file, vertex.locked);
        ChunkedFile::write_bool(file, vertex.strict);
        ChunkedFile::write_padding(file, 0x16);
    }
    ChunkedFile::write_padding(file, 0x3c);
}

void NoLimits2CustomTrackChunk::read(File* file) {
    closed_circuit = ChunkedFile::read_bool(file);
    start_roll_angle_in_degrees = ChunkedFile::read_double(file);
    start_roll_vertical = ChunkedFile::read_bool(file);
    end_roll_angle_in_degrees = ChunkedFile::read_double(file);
    end_roll_vertical = ChunkedFile::read_bool(file);
    ChunkedFile::skip(file, 0x35);
    auto const count = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
    vertices.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(count)));
    for (std::int32_t index = 0; index < count; ++index) {
        auto const x = ChunkedFile::read_double(file);
        auto const y = ChunkedFile::read_double(file);
        auto const z = ChunkedFile::read_double(file);
        auto const w = ChunkedFile::read_double(file);
        auto const locked = ChunkedFile::read_bool(file);
        auto const strict = ChunkedFile::read_bool(file);
        ChunkedFile::skip(file, 0x16);
        vertices.push_back({.position = {.x = x, .y = y, .z = z, .w = w}, .locked = locked, .strict = strict});
    }
    ChunkedFile::skip(file, 0x3c);
}

ChunkedFileChunk* NoLimits2CustomTrackChunk::create_sub_chunk(File*, std::uint32_t sub_identifier, std::uint32_t, ChunkedFileChunkOwner*) {
    switch (sub_identifier) {
    case chunk_identifier("SEPA"):
        return append_new_chunk<NoLimits2SeparatorPointChunk>(separator_chunks);
    case chunk_identifier("4DPM"):
        return append_new_chunk<NoLimits2FourDParameterPointChunk>(four_d_parameter_chunks);
    case chunk_identifier("ROLL"):
        return append_new_chunk<NoLimits2RollPointChunk>(roll_point_chunks);
    case chunk_identifier("SECT"):
        return install_new_chunk<NoLimits2SectionChunk>(section);
    case chunk_identifier("SEGM"):
        return install_new_chunk<NoLimits2SegmentChunk>(segment);
    case chunk_identifier("SRNP"):
        return append_new_chunk<NoLimits2SupportRailNodePointChunk>(support_rail_node_chunks,
                                                                       [](NoLimits2SupportRailNodePointChunk& created) {
                                                                           created.color = PackedColor{0xff000000};
                                                                       });
    case chunk_identifier("TTRG"):
        return append_new_chunk<NoLimits2TrackTriggerPointChunk>(track_trigger_chunks);
    default:
        return nullptr;
    }
}

ChunkedFileChunk* NoLimits2CustomTrackChunk::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner*) const {
    if (auto* const found = chunk_at(roll_point_chunks, index)) {
        return found;
    }
    if (auto* const found = chunk_at(separator_chunks, index)) {
        return found;
    }
    if (auto* const found = chunk_at(four_d_parameter_chunks, index)) {
        return found;
    }
    if (auto* const found = chunk_at(track_trigger_chunks, index)) {
        return found;
    }
    if (auto* const found = chunk_at(support_rail_node_chunks, index)) {
        return found;
    }
    return indexed_sub_chunk({segment.get(), section.get()}, index);
}
}
