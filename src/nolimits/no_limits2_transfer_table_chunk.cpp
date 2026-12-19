#include "nolimits/no_limits2_transfer_table_chunk.hpp"

#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <cstdint>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2TransferTableChunk::identifier() const {
    return chunk_identifier("TRTB");
}

void NoLimits2TransferTableChunk::write(File* file) const {
    ChunkedFile::write_uint32(file, default_track_index);
    ChunkedFile::write_double(file, table_length);
    ChunkedFile::write_double(file, lane_spacing);
    ChunkedFile::write_bool(file, display_structure);
    ChunkedFile::write_bool(file, reserved);
    ChunkedFile::write_padding(file, 0x1e);
}

void NoLimits2TransferTableChunk::read(File* file) {
    default_track_index = ChunkedFile::read_uint32(file);
    table_length = ChunkedFile::read_double(file);
    lane_spacing = ChunkedFile::read_double(file);
    display_structure = ChunkedFile::read_bool(file);
    reserved = ChunkedFile::read_bool(file);
    ChunkedFile::skip(file, 0x1e);
}
}
