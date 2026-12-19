#include "engine/dds_file.hpp"

#include "engine/dds_image_level.hpp"

#include <cstdint>
#include <utility>
#include <vector>

namespace engine {
std::uint32_t DDSImage::padded_to_block(std::int32_t length) {
    auto const remainder = length % 4;
    auto const padding = remainder == 0 ? 0 : 4 - remainder;
    return static_cast<std::uint32_t>(padding) + static_cast<std::uint32_t>(length);
}

std::int32_t DDSImage::block_compressed_bytes(std::int32_t width, std::int32_t height) {
    return static_cast<std::int32_t>(padded_to_block(width) * padded_to_block(height));
}

bool DDSImage::load(DDSFormat format, std::int32_t width, std::int32_t height, std::int32_t mipmap_count, File* file) {
    owned_data = {};
    if (mipmap_count < 1) {
        return true;
    }
    auto const level_count = static_cast<std::uint32_t>(mipmap_count);
    std::uint64_t total_size = 0;
    for (std::uint32_t level = 0; level < level_count; ++level) {
        std::int64_t level_size = 0;
        auto const width_value = static_cast<std::uint32_t>(width);
        auto const height_value = static_cast<std::uint32_t>(height);
        switch (format) {
        case DDSFormat::bgr555:
        case DDSFormat::bgra5551:
        case DDSFormat::bgra4444:
        case DDSFormat::bgr565:
        case DDSFormat::luminance_alpha:
            level_size = static_cast<std::int32_t>(height_value * width_value * 2);
            break;
        case DDSFormat::bgrx8:
        case DDSFormat::bgra8:
            level_size = static_cast<std::int32_t>(height_value * width_value * 4);
            break;
        case DDSFormat::bgr8:
            level_size = static_cast<std::int32_t>(height_value * width_value * 3);
            break;
        case DDSFormat::dxt1:
        case DDSFormat::dxt3:
        case DDSFormat::dxt5: {
            auto const bytes = block_compressed_bytes(width, height);
            level_size = format == DDSFormat::dxt1 ? bytes / 2 : bytes;
            break;
        }
        case DDSFormat::red_green:
            level_size = block_compressed_bytes(width, height);
            break;
        default:
            break;
        }
        auto& entry = levels[level];
        entry.data_size = static_cast<std::uint64_t>(level_size);
        entry.size = {.width = width, .height = height};
        total_size += static_cast<std::uint64_t>(level_size);
        width = width > 1 ? static_cast<std::int32_t>(static_cast<std::uint32_t>(width) >> 1) : width;
        height = height > 1 ? static_cast<std::int32_t>(static_cast<std::uint32_t>(height) >> 1) : height;
    }
    if (total_size != 0) {
        owned_data.resize(total_size);
        if (file->read(owned_data.data(), total_size, 1) != 1) {
            owned_data = {};
            return false;
        }
    }
    std::uint64_t consumed = 0;
    for (std::uint32_t level = 0; level < level_count; ++level) {
        levels[level].data = owned_data.data() + consumed;
        consumed += levels[level].data_size;
    }
    return true;
}
}
