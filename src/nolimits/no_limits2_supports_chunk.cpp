#include "nolimits/no_limits2_supports_chunk.hpp"

#include "nolimits/no_limits2_beam_chunk.hpp"
#include "nolimits/no_limits2_footer_nodes_chunk.hpp"
#include "nolimits/no_limits2_free_nodes_chunk.hpp"
#include "nolimits/no_limits2_supports_prefab_table_chunk.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2SupportsChunk::identifier() const {
    return chunk_identifier("SUPP");
}

void NoLimits2SupportsChunk::write(File* file) const {
    ChunkedFile::write_padding(file, 0x20);
}

void NoLimits2SupportsChunk::read(File* file) {
    ChunkedFile::skip(file, 0x20);
}

ChunkedFileChunk* NoLimits2SupportsChunk::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner*) const {
    return indexed_sub_chunk({free_nodes.get(), footer_nodes.get(), beams.get(), prefab_table.get()}, index);
}

ChunkedFileChunk* NoLimits2SupportsChunk::create_sub_chunk(File*, std::uint32_t sub_identifier, std::uint32_t, ChunkedFileChunkOwner*) {
    switch (sub_identifier) {
    case chunk_identifier("FREE"):
        return install_new_chunk<NoLimits2FreeNodesChunk>(free_nodes);
    case chunk_identifier("FOOT"):
        return install_new_chunk<NoLimits2FooterNodesChunk>(footer_nodes);
    case chunk_identifier("BEAM"):
        return install_new_chunk<NoLimits2BeamChunk>(beams);
    case chunk_identifier("PRFT"):
        return install_new_chunk<NoLimits2SupportsPrefabTableChunk>(prefab_table);
    default:
        return nullptr;
    }
}
}
