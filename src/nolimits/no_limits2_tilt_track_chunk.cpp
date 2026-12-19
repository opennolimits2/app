#include "nolimits/no_limits2_tilt_track_chunk.hpp"

#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <cstdint>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2TiltTrackChunk::identifier() const {
    return chunk_identifier("TILT");
}

void NoLimits2TiltTrackChunk::write(File* file) const {
    ChunkedFile::write_double(file, drop_angle);
    ChunkedFile::write_double(file, table_length);
    ChunkedFile::write_float(file, wait_before_drop);
    ChunkedFile::write_float(file, wait_after_drop);
    ChunkedFile::write_bool(file, display_structure);
    ChunkedFile::write_padding(file, 0x27);
}

void NoLimits2TiltTrackChunk::read(File* file) {
    drop_angle = ChunkedFile::read_double(file);
    table_length = ChunkedFile::read_double(file);
    wait_before_drop = ChunkedFile::read_float(file);
    wait_after_drop = ChunkedFile::read_float(file);
    display_structure = ChunkedFile::read_bool(file);
    ChunkedFile::skip(file, 0x27);
}
}
