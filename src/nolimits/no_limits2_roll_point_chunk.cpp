#include "nolimits/no_limits2_roll_point_chunk.hpp"

#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <cstdint>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2RollPointChunk::identifier() const {
    return chunk_identifier("ROLL");
}

void NoLimits2RollPointChunk::write(File* file) const {
    ChunkedFile::write_double(file, position);
    ChunkedFile::write_double(file, angle_in_degrees);
    ChunkedFile::write_bool(file, vertical);
    ChunkedFile::write_bool(file, strict);
    ChunkedFile::write_padding(file, 0x12);
}

void NoLimits2RollPointChunk::read(File* file) {
    position = ChunkedFile::read_double(file);
    angle_in_degrees = ChunkedFile::read_double(file);
    vertical = ChunkedFile::read_bool(file);
    strict = ChunkedFile::read_bool(file);
    ChunkedFile::skip(file, 0x12);
}
}
