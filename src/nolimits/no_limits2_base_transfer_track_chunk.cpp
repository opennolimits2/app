#include "nolimits/no_limits2_base_transfer_track_chunk.hpp"

#include "nolimits/no_limits2_section_chunk.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>

namespace nolimits {
namespace {
using engine::File;
}

ChunkedFileChunk* NoLimits2BaseTransferTrackChunk::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner*) const {
    return indexed_sub_chunk({section.get()}, index);
}

ChunkedFileChunk* NoLimits2BaseTransferTrackChunk::create_sub_chunk(File*, std::uint32_t sub_identifier, std::uint32_t, ChunkedFileChunkOwner*) {
    if (sub_identifier != chunk_identifier("SECT")) {
        return nullptr;
    }
    return install_new_chunk<NoLimits2SectionChunk>(section);
}
}
