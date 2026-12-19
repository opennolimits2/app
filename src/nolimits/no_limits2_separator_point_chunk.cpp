#include "nolimits/no_limits2_separator_point_chunk.hpp"

#include "nolimits/no_limits2_section_chunk.hpp"
#include "nolimits/no_limits2_segment_chunk.hpp"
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

std::uint32_t NoLimits2SeparatorPointChunk::identifier() const {
    return chunk_identifier("SEPA");
}

void NoLimits2SeparatorPointChunk::write(File* file) const {
    ChunkedFile::write_double(file, position);
    ChunkedFile::write_padding(file, 0x1c);
}

void NoLimits2SeparatorPointChunk::read(File* file) {
    position = ChunkedFile::read_double(file);
    ChunkedFile::skip(file, 0x1c);
}

ChunkedFileChunk* NoLimits2SeparatorPointChunk::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner*) const {
    return indexed_sub_chunk({segment.get(), section.get()}, index);
}

ChunkedFileChunk* NoLimits2SeparatorPointChunk::create_sub_chunk(File*, std::uint32_t sub_identifier, std::uint32_t, ChunkedFileChunkOwner*) {
    switch (sub_identifier) {
    case chunk_identifier("SEGM"):
        return install_new_chunk<NoLimits2SegmentChunk>(segment);
    case chunk_identifier("SECT"):
        return install_new_chunk<NoLimits2SectionChunk>(section);
    default:
        return nullptr;
    }
}
}
