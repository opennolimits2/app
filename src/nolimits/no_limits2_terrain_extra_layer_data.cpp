#include "nolimits/no_limits2_terrain_extra_layer_data.hpp"

#include <cstdint>

namespace nolimits {
namespace {
using engine::ChunkedFile;
}

std::uint32_t NoLimits2TerrainExtraLayerData::identifier() const {
    return chunk_identifier("TERD");
}

void NoLimits2TerrainExtraLayerData::write(engine::File* file) const {
    ChunkedFile::write_uint32(file, layer_index);
    ChunkedFile::write_bool(file, detail_mode == TerrainLayerDetailMode::mask_and_fade);
    ChunkedFile::write_float(file, detail_fade_start);
    ChunkedFile::write_float(file, detail_fade_end);
    ChunkedFile::write_path(file, &detail_mask_texture);
    ChunkedFile::write_float(file, detail_mask_repeats);
    ChunkedFile::write_unicode_string(file, description);
    ChunkedFile::write_path(file, nullptr);
    ChunkedFile::write_padding(file, 0x60);
}

void NoLimits2TerrainExtraLayerData::read(engine::File* file) {
    layer_index = ChunkedFile::read_uint32(file);
    detail_mode = ChunkedFile::read_bool(file) ? TerrainLayerDetailMode::mask_and_fade : TerrainLayerDetailMode::multiply;
    detail_fade_start = ChunkedFile::read_float(file);
    detail_fade_end = ChunkedFile::read_float(file);
    ChunkedFile::read_path(file, &detail_mask_texture);
    detail_mask_repeats = ChunkedFile::read_float(file);
    ChunkedFile::read_unicode_string(file, description);
    ChunkedFile::read_path(file, nullptr);
    ChunkedFile::skip(file, 0x60);
}
}
