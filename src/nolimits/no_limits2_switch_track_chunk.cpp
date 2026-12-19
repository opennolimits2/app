#include "nolimits/no_limits2_switch_track_chunk.hpp"

#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <cstdint>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2SwitchTrackChunk::identifier() const {
    return chunk_identifier("SWTR");
}

void NoLimits2SwitchTrackChunk::write(File* file) const {
    ChunkedFile::write_uint32(file, mirrored);
    ChunkedFile::write_uint32(file, motion);
    ChunkedFile::write_uint32(file, default_track_index);
    ChunkedFile::write_bool(file, display_structure);
    ChunkedFile::write_padding(file, 0x1b);
}

void NoLimits2SwitchTrackChunk::read(File* file) {
    mirrored = ChunkedFile::read_uint32(file);
    motion = ChunkedFile::read_uint32(file);
    default_track_index = ChunkedFile::read_uint32(file);
    display_structure = ChunkedFile::read_bool(file);
    ChunkedFile::skip(file, 0x1b);
}
}
