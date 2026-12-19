#include "nolimits/no_limits2_user_texture_scenery_info_chunk.hpp"

#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <cstdint>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2UserTextureSceneryInfoChunk::identifier() const {
    return chunk_identifier("SCUT");
}

void NoLimits2UserTextureSceneryInfoChunk::write(File* file) const {
    ChunkedFile::write_uint32(file, instance_index);
    ChunkedFile::write_uint32(file, texture_slot);
    ChunkedFile::write_padding(file, 0x20);
    ChunkedFile::write_path(file, &texture);
}

void NoLimits2UserTextureSceneryInfoChunk::read(File* file) {
    instance_index = ChunkedFile::read_uint32(file);
    texture_slot = ChunkedFile::read_uint32(file);
    ChunkedFile::skip(file, 0x20);
    ChunkedFile::read_path(file, &texture);
}
}
