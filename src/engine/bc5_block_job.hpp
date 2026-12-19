#pragma once

#include "engine/block_compression.hpp"
#include "engine/texture_compression.hpp"
#include "engine/texture_image.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
struct Bc5BlockJob {
    using Block = Bc5Block;

    std::int32_t blocks_per_row = 0;
    bool aligned = false;
    std::size_t block_bytes = 0;
    std::int32_t width = 0;
    std::int32_t height = 0;
    bool bgra = false;
    std::int32_t pitch = 0;
    std::uint8_t* destination = nullptr;
    std::uint8_t const* source = nullptr;

    static Bc5BlockJob from(BlockJobSettings const& settings);
    void operator()(std::int32_t begin, std::int32_t end) const;
};
}
