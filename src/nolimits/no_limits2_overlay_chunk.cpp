#include "nolimits/no_limits2_overlay_chunk.hpp"

#include <cstdint>

namespace nolimits {
namespace {
using engine::ChunkedFile;
}

std::uint32_t NoLimits2OverlayChunk::identifier() const {
    return chunk_identifier("OVLY");
}

void NoLimits2OverlayChunk::write(engine::File* file) const {
    ChunkedFile::write_path(file, &image);
    ChunkedFile::write_vector3(file, center);
    ChunkedFile::write_float(file, size);
    ChunkedFile::write_uint8(file, transparency);
    ChunkedFile::write_float(file, rotation);
    ChunkedFile::write_uint8(file, view_index);
    ChunkedFile::write_padding(file, 0xf);
}

void NoLimits2OverlayChunk::read(engine::File* file) {
    ChunkedFile::read_path(file, &image);
    center = ChunkedFile::read_vector3(file);
    size = ChunkedFile::read_float(file);
    transparency = ChunkedFile::read_uint8(file);
    rotation = ChunkedFile::read_float(file);
    view_index = ChunkedFile::read_uint8(file);
    ChunkedFile::skip(file, 0xf);
}
}
