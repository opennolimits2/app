#include "nolimits/no_limits2_style_option_chunk.hpp"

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

std::uint32_t NoLimits2StyleOptionChunk::identifier() const {
    return chunk_identifier("CSOP");
}

void NoLimits2StyleOptionChunk::write(File* file) const {
    ChunkedFile::write_string(file, option);
    ChunkedFile::write_padding(file, 0x20);
}

void NoLimits2StyleOptionChunk::read(File* file) {
    ChunkedFile::read_string(file, &option);
    ChunkedFile::skip(file, 0x20);
}
}
