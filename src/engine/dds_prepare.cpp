#include "engine/dds_image_level.hpp"

#include "engine/dds_file.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace engine {

namespace {

constexpr std::int32_t SIXTEEN_BYTE_BLOCK_SHIFT = 4;
constexpr std::uint32_t FORMAT_TABLE_SIZE = 12;

}

template <typename FlipBlock>
void DDSImageLevel::flip_block_compressed(std::int32_t block_shift, FlipBlock flip_block) const {
    auto const remainder = size.height % 4;
    auto const rows = size.height / 4 + (remainder != 0 ? 1 : 0);
    auto const columns = size.width / 4 + ((size.width & 3) != 0 ? 1 : 0);
    auto const last_row_height = remainder == 0 ? 4 : remainder;
    auto* const pixels = const_cast<std::uint8_t*>(data);
    if (rows > 1) {
        if (columns < 1) {
            return;
        }
        auto const row_bytes = static_cast<std::int32_t>(static_cast<std::uint32_t>(columns) << block_shift);
        auto bottom_offset = static_cast<std::int32_t>((static_cast<std::uint32_t>(rows) - 1) * static_cast<std::uint32_t>(columns) << block_shift);
        auto top_offset = std::int32_t{0};
        auto const pair_count = rows / 2;
        auto const word_count = static_cast<std::size_t>(columns) << (block_shift - 3);
        for (std::int32_t pair = 0; pair != pair_count; ++pair) {
            auto* const first = at_offset(pixels, top_offset);
            auto* const second = at_offset(pixels, bottom_offset);
            for (std::size_t index = 0; index < word_count; ++index) {
                std::uint64_t first_word;
                std::uint64_t second_word;
                std::memcpy(&first_word, first + index * sizeof(first_word), sizeof(first_word));
                std::memcpy(&second_word, second + index * sizeof(second_word), sizeof(second_word));
                std::memcpy(first + index * sizeof(first_word), &second_word, sizeof(second_word));
                std::memcpy(second + index * sizeof(second_word), &first_word, sizeof(first_word));
            }
            top_offset = static_cast<std::int32_t>(static_cast<std::uint32_t>(top_offset) + static_cast<std::uint32_t>(row_bytes));
            bottom_offset = static_cast<std::int32_t>(static_cast<std::uint32_t>(bottom_offset) - static_cast<std::uint32_t>(row_bytes));
        }
    }
    if (rows < 1 || columns < 1) {
        return;
    }
    auto const row_bytes = static_cast<std::int32_t>(static_cast<std::uint32_t>(columns) << block_shift);
    auto row_offset = std::int32_t{0};
    for (std::int32_t row = 0; row != rows; ++row) {
        auto block_offset = row_offset;
        for (std::int32_t column = 0; column != columns; ++column) {
            flip_block(at_offset(pixels, block_offset), last_row_height);
            block_offset = static_cast<std::int32_t>(static_cast<std::uint32_t>(block_offset) + (1u << block_shift));
        }
        row_offset = static_cast<std::int32_t>(static_cast<std::uint32_t>(row_offset) + static_cast<std::uint32_t>(row_bytes));
    }
}

void DDSFile::prepare_images() {
    auto const level_count = mipmap_count;
    if (images.empty() || level_count < 1) {
        return;
    }
    for (auto const& image : images) {
        for (std::int64_t level_index = 0; level_index != level_count; ++level_index) {
            auto const selector = static_cast<std::uint32_t>(format) - 1;
            if (selector >= FORMAT_TABLE_SIZE) {
                continue;
            }
            auto& level = image->levels[static_cast<std::size_t>(level_index)];
            switch (format) {
            case DDSFormat::bgr555:
            case DDSFormat::bgra5551:
            case DDSFormat::bgra4444:
            case DDSFormat::bgr565:
            case DDSFormat::luminance_alpha:
                level.flip_uncompressed(2);
                break;
            case DDSFormat::bgrx8:
            case DDSFormat::bgra8:
                level.flip_uncompressed(4);
                break;
            case DDSFormat::bgr8:
                level.flip_uncompressed(3);
                break;
            case DDSFormat::dxt1:
                level.flip_block_compressed(3, [](std::uint8_t* block, std::int32_t last_row_height) {
                    flip_color_indices(block + 4, last_row_height);
                });
                break;
            case DDSFormat::dxt3:
                level.flip_block_compressed(SIXTEEN_BYTE_BLOCK_SHIFT, [](std::uint8_t* block, std::int32_t last_row_height) {
                    if (last_row_height == 4) {
                        swap_halfwords(block, 0, 6);
                        swap_halfwords(block, 2, 4);
                    } else if (last_row_height == 3) {
                        swap_halfwords(block, 0, 4);
                    } else if (last_row_height == 2) {
                        swap_halfwords(block, 0, 2);
                    } else {
                        return;
                    }
                    flip_color_indices(block + 12, last_row_height);
                });
                break;
            case DDSFormat::dxt5:
                level.flip_block_compressed(SIXTEEN_BYTE_BLOCK_SHIFT, [](std::uint8_t* block, std::int32_t last_row_height) {
                    if (last_row_height != 4 && last_row_height != 3 && last_row_height != 2) {
                        return;
                    }
                    flip_alpha_indices(block + 2, last_row_height);
                    flip_color_indices(block + 12, last_row_height);
                });
                break;
            case DDSFormat::red_green:
                level.flip_block_compressed(SIXTEEN_BYTE_BLOCK_SHIFT, [](std::uint8_t* block, std::int32_t last_row_height) {
                    flip_alpha_indices(block + 2, last_row_height);
                    flip_alpha_indices(block + 10, last_row_height);
                });
                break;
            case DDSFormat::none:
                break;
            }
        }
    }
}

}
