#pragma once

#include "engine/bc2_block.hpp"
#include "engine/texture_compression.hpp"
#include "engine/texture_image.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
struct Dxt3BlockJob {
    using Block = Bc2Block;

    std::int32_t width = 0;
    std::int32_t height = 0;
    std::int32_t blocks_per_row = 0;
    std::uint8_t* destination = nullptr;
    bool aligned = false;
    std::uint8_t const* source = nullptr;
    std::int32_t pitch = 0;
    bool bgra = false;
    std::size_t block_bytes = 0;

    static Dxt3BlockJob from(BlockJobSettings const& settings);
    void operator()(std::int32_t begin, std::int32_t end) const;
};
}
