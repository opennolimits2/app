#include "nolimits/no_limits2_special_track_chunk.hpp"

#include "nolimits/no_limits2_segment_chunk.hpp"
#include "nolimits/no_limits2_switch_track_chunk.hpp"
#include "nolimits/no_limits2_tilt_track_chunk.hpp"
#include "nolimits/no_limits2_transfer_table_chunk.hpp"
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

std::uint32_t NoLimits2SpecialTrackChunk::identifier() const {
    return chunk_identifier("SPTK");
}

void NoLimits2SpecialTrackChunk::write(File* file) const {
    ChunkedFile::write_unicode_string(file, name);
    ChunkedFile::write_uint32(file, special_track_type);
    ChunkedFile::write_double(file, placement_position.x);
    ChunkedFile::write_double(file, placement_position.y);
    ChunkedFile::write_double(file, placement_position.z);
    ChunkedFile::write_double(file, placement_rotation.x);
    ChunkedFile::write_double(file, placement_rotation.y);
    ChunkedFile::write_double(file, placement_rotation.z);
    ChunkedFile::write_uint32(
        file, checked_count(socket_connections.size(), MAXIMUM_TABLE_ENTRY_COUNT));
    ChunkedFile::write_uint32(file, checked_count(plug_connections.size(), MAXIMUM_TABLE_ENTRY_COUNT));
    for (std::size_t index = 0; index < socket_connections.size(); ++index) {
        ChunkedFile::write_uint32(file, socket_connections[index]);
    }
    for (std::size_t index = 0; index < plug_connections.size(); ++index) {
        ChunkedFile::write_uint32(file, plug_connections[index]);
    }
    ChunkedFile::write_float(file, switch_time);
    ChunkedFile::write_bool(file, locked);
    ChunkedFile::write_padding(file, 0x3b);
}

void NoLimits2SpecialTrackChunk::read(File* file) {
    ChunkedFile::read_unicode_string(file, name);
    special_track_type = ChunkedFile::read_uint32(file);
    placement_position.x = ChunkedFile::read_double(file);
    placement_position.y = ChunkedFile::read_double(file);
    placement_position.z = ChunkedFile::read_double(file);
    placement_rotation.x = ChunkedFile::read_double(file);
    placement_rotation.y = ChunkedFile::read_double(file);
    placement_rotation.z = ChunkedFile::read_double(file);
    auto const socket_count = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
    auto const plug_count = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
    socket_connections.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(socket_count)));
    plug_connections.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(plug_count)));
    for (std::int32_t index = 0; index < socket_count; ++index) {
        socket_connections.push_back(ChunkedFile::read_uint32(file));
    }
    for (std::int32_t index = 0; index < plug_count; ++index) {
        plug_connections.push_back(ChunkedFile::read_uint32(file));
    }
    switch_time = ChunkedFile::read_float(file);
    locked = ChunkedFile::read_bool(file);
    ChunkedFile::skip(file, 0x3b);
}

ChunkedFileChunk* NoLimits2SpecialTrackChunk::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner*) const {
    for (auto* candidate : {transfer_table.get(), tilt_track.get(), switch_track.get()}) {
        if (candidate == nullptr) {
            continue;
        }
        if (index == 0) {
            return candidate;
        }
        --index;
    }
    auto const count = checked_count(branch_segment_chunks.size(), MAXIMUM_TABLE_ENTRY_COUNT);
    if (index < count) {
        return branch_segment_chunks[index].get();
    }
    return nullptr;
}

ChunkedFileChunk* NoLimits2SpecialTrackChunk::create_sub_chunk(File*, std::uint32_t sub_identifier, std::uint32_t, ChunkedFileChunkOwner*) {
    switch (sub_identifier) {
    case chunk_identifier("SEGM"):
        return append_new_chunk<NoLimits2SegmentChunk>(branch_segment_chunks);
    case chunk_identifier("TRTB"):
        return install_new_chunk<NoLimits2TransferTableChunk>(transfer_table);
    case chunk_identifier("TILT"):
        return install_new_chunk<NoLimits2TiltTrackChunk>(tilt_track);
    case chunk_identifier("SWTR"):
        return install_new_chunk<NoLimits2SwitchTrackChunk>(switch_track);
    default:
        return nullptr;
    }
}
}
