#include "nolimits/no_limits2_support_rail_node_point_chunk.hpp"

#include "nolimits/no_limits2_support_prefab_parameter_chunk.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <utility>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2SupportRailNodePointChunk::identifier() const {
    return chunk_identifier("SRNP");
}

void NoLimits2SupportRailNodePointChunk::write(File* file) const {
    ChunkedFile::write_double(file, position);
    ChunkedFile::write_uint8(file, 0);
    ChunkedFile::write_color(file, color);
    ChunkedFile::write_uint32(file, prefab_type);
    ChunkedFile::write_double(file, size);
    ChunkedFile::write_uint32(file, one_based_prefab_index);
    ChunkedFile::write_uint32(file, flags);
    ChunkedFile::write_padding(file, 8);
}

void NoLimits2SupportRailNodePointChunk::read(File* file) {
    position = ChunkedFile::read_double(file);
    ChunkedFile::read_uint8(file);
    color = ChunkedFile::read_color(file);
    prefab_type = ChunkedFile::read_uint32(file);
    size = ChunkedFile::read_double(file);
    one_based_prefab_index = ChunkedFile::read_uint32(file);
    flags = ChunkedFile::read_uint32(file);
    ChunkedFile::skip(file, 8);
}

ChunkedFileChunk* NoLimits2SupportRailNodePointChunk::create_sub_chunk(File*, std::uint32_t sub_identifier, std::uint32_t,
                                                                          ChunkedFileChunkOwner* owner) {
    if (sub_identifier == chunk_identifier("SPPM")) {
        auto created = std::make_unique<NoLimits2SupportPrefabParameterChunk>();
        created->rail_node_point = const_cast<NoLimits2SupportRailNodePointChunk*>(this);
        created->param_index = -1;
        *owner = std::move(created);
    }
    return owner->get();
}
}
