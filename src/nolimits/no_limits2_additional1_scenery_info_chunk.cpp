#include "nolimits/no_limits2_additional1_scenery_info_chunk.hpp"

#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <cstdint>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2Additional1SceneryInfoChunk::identifier() const {
    return chunk_identifier("SCAI");
}

void NoLimits2Additional1SceneryInfoChunk::write(File* file) const {
    ChunkedFile::write_uint32(file, instance_index);
    ChunkedFile::write_bool(file, hidden);
    ChunkedFile::write_uint32(file, reserved_value);
    ChunkedFile::write_padding(file, 0x1b);
}

void NoLimits2Additional1SceneryInfoChunk::read(File* file) {
    instance_index = ChunkedFile::read_uint32(file);
    hidden = ChunkedFile::read_bool(file);
    reserved_value = ChunkedFile::read_uint32(file);
    ChunkedFile::skip(file, 0x1b);
}
}
