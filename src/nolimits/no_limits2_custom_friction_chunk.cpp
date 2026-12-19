#include "nolimits/no_limits2_custom_friction_chunk.hpp"

#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cstdint>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2CustomFrictionChunk::identifier() const {
    return chunk_identifier("CUFR");
}

void NoLimits2CustomFrictionChunk::write(File* file) const {
    ChunkedFile::write_double(file, constant);
    ChunkedFile::write_double(file, quadratic);
    ChunkedFile::write_padding(file, 0x20);
}

void NoLimits2CustomFrictionChunk::read(File* file) {
    constant = std::max(ChunkedFile::read_double(file), 0.0);
    quadratic = std::max(ChunkedFile::read_double(file), 0.0);
    ChunkedFile::skip(file, 0x20);
}
}
