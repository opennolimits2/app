#include "nolimits/no_limits2_terrain_user_layer_data.hpp"

#include "engine/allege.hpp"

#include <cstdint>

namespace nolimits {
namespace {
using engine::ChunkedFile;
}

std::uint32_t NoLimits2TerrainUserLayerData::identifier() const {
    return chunk_identifier("TERE");
}

void NoLimits2TerrainUserLayerData::write(engine::File* file) const {
    ChunkedFile::write_uint32(file, layer_index);
    ASSERT(vertices.size() < UINT32_MAX);
    ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(vertices.size()));
    for (auto const& vertex : vertices) {
        ChunkedFile::write_uint16(file, vertex.x);
        ChunkedFile::write_uint16(file, vertex.z);
    }
    ChunkedFile::write_padding(file, 0x64);
}

void NoLimits2TerrainUserLayerData::read(engine::File* file) {
    layer_index = ChunkedFile::read_uint32(file);
    auto const count = ChunkedFile::read_uint32(file);
    if (count == UINT32_MAX) {
        ChunkedFile::throw_invalid_data(nullptr);
    }
    vertices.resize(count);
    for (auto& vertex : vertices) {
        vertex.x = ChunkedFile::read_uint16(file);
        vertex.z = ChunkedFile::read_uint16(file);
    }
    ChunkedFile::skip(file, 0x64);
}
}
