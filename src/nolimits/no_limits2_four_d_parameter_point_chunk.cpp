#include "nolimits/no_limits2_four_d_parameter_point_chunk.hpp"

#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <cstdint>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2FourDParameterPointChunk::identifier() const {
    return chunk_identifier("4DPM");
}

void NoLimits2FourDParameterPointChunk::write(File* file) const {
    ChunkedFile::write_double(file, position);
    ChunkedFile::write_double(file, parameter);
    ChunkedFile::write_padding(file, 0x14);
}

void NoLimits2FourDParameterPointChunk::read(File* file) {
    position = ChunkedFile::read_double(file);
    parameter = ChunkedFile::read_double(file);
    ChunkedFile::skip(file, 0x14);
}
}
