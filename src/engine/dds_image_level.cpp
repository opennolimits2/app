#include "engine/dds_image_level.hpp"

#include "engine/aligned_memory.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace engine {
std::uint8_t* DDSImageLevel::at_offset(std::uint8_t* bytes, std::int32_t offset) {
    return bytes + static_cast<std::int64_t>(offset);
}

void DDSImageLevel::flip_uncompressed(std::int32_t bytes_per_pixel) const {
    auto const width = size.width;
    auto const height = size.height;
    auto const row_bytes = static_cast<std::int64_t>(static_cast<std::int32_t>(static_cast<std::uint32_t>(width) * static_cast<std::uint32_t>(bytes_per_pixel)));
    std::uint8_t* temporary = nullptr;
    if (width != 0) {
        temporary = static_cast<std::uint8_t*>(allocate_aligned_memory(static_cast<std::size_t>(row_bytes)));
    }
    if (height >= 2) {
        auto* const pixels = const_cast<std::uint8_t*>(data);
        auto* top = pixels;
        auto pair_count = static_cast<std::uint64_t>(static_cast<std::uint32_t>(height)) >> 1;
        auto bottom_offset = static_cast<std::int32_t>(
            static_cast<std::uint32_t>(static_cast<std::uint32_t>(width) * static_cast<std::uint32_t>(height - 1)) * static_cast<std::uint32_t>(bytes_per_pixel));
        do {
            std::memcpy(temporary, top, static_cast<std::size_t>(row_bytes));
            auto* const bottom = at_offset(pixels, bottom_offset);
            std::memcpy(top, bottom, static_cast<std::size_t>(row_bytes));
            std::memcpy(bottom, temporary, static_cast<std::size_t>(row_bytes));
            bottom_offset = static_cast<std::int32_t>(static_cast<std::uint32_t>(bottom_offset) - static_cast<std::uint32_t>(row_bytes));
            top += row_bytes;
            --pair_count;
        } while (pair_count != 0);
    }
    if (temporary != nullptr) {
        free_aligned_memory(temporary);
    }
}
}
