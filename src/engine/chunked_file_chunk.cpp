#include "engine/chunked_file.hpp"

#include "engine/allege.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <vector>

namespace engine {
std::uint32_t ChunkedFileChunk::checked_count(std::size_t count, std::size_t limit) {
    ASSERT(count < limit);
    return static_cast<std::uint32_t>(count);
}

ChunkedFileChunk* ChunkedFileChunk::indexed_sub_chunk(std::initializer_list<ChunkedFileChunk*> candidates, std::uint32_t index) {
    for (auto* candidate : candidates) {
        if (candidate == nullptr) {
            continue;
        }
        if (index == 0) {
            return candidate;
        }
        --index;
    }
    return nullptr;
}

ChunkedFileChunk* ChunkedFileChunk::chunk_at(std::vector<std::unique_ptr<ChunkedFileChunk>> const& chunks, std::uint32_t& index) {
    auto const count = checked_count(chunks.size(), MAXIMUM_TABLE_ENTRY_COUNT);
    if (index < count) {
        return chunks[index].get();
    }
    index -= count;
    return nullptr;
}

void ChunkedFileChunk::write(File*) const {}

void ChunkedFileChunk::read(File*) {}

ChunkedFileChunk* ChunkedFileChunk::create_sub_chunk(File*, std::uint32_t, std::uint32_t, ChunkedFileChunkOwner*) {
    return nullptr;
}

ChunkedFileChunk* ChunkedFileChunk::sub_chunk(File*, std::uint32_t, ChunkedFileChunkOwner*) const {
    return nullptr;
}

void ChunkedFileChunk::sub_chunk_read(ChunkedFileChunk*) {}

void ChunkedFileChunk::sub_chunk_written(ChunkedFileChunk*) const {}

void ChunkedFileChunk::read_finished(File*) {}
}
