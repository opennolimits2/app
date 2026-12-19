#pragma once

#include "engine/allege.hpp"
#include "engine/chunked_file.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/section.hpp"
#include "nolimits/segment_section_part.hpp"
#include "nolimits/track.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>

namespace nolimits {
inline constexpr std::uint64_t maximum_element_count = 0x7fffffff;

template <typename Chunk>
Chunk& as_chunk(std::unique_ptr<engine::ChunkedFileChunk> const& chunk) {
    return *static_cast<Chunk*>(chunk.get());
}

template <typename Chunk>
Chunk* owned_chunk(std::unique_ptr<engine::ChunkedFileChunk> const& owner) {
    return static_cast<Chunk*>(owner.get());
}
}
