#pragma once

#include "engine/bc1_block.hpp"
#include "engine/texture_compression.hpp"
#include "engine/texture_image.hpp"

#include <cstdint>

namespace engine {
struct Dxt1BlockJob {
    using Block = Bc1Block;

    std::int32_t blocks_per_row = 0;
    bool aligned = false;
    std::uint8_t const* source = nullptr;
    std::int32_t pitch = 0;
    std::uint8_t* destination = nullptr;
    bool bgra = false;
    std::int32_t height = 0;
    std::int32_t width = 0;

    static Dxt1BlockJob from(BlockJobSettings const& settings);
    void operator()(std::int32_t begin, std::int32_t end) const;
};
}
