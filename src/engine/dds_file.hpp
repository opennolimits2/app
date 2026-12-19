#pragma once

#include "engine/allege.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/dds_image_level.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
enum class DDSFormat : std::uint8_t {
    none = 0,
    bgr555 = 1,
    bgra5551 = 2,
    bgra4444 = 3,
    bgr565 = 4,
    bgrx8 = 5,
    bgra8 = 6,
    bgr8 = 7,
    dxt1 = 8,
    dxt3 = 9,
    dxt5 = 10,
    luminance_alpha = 11,
    red_green = 12,
};

enum class DDSTextureType : std::uint8_t {
    none = 0,
    two_dimensional = 1,
    volume = 2,
    cube_map = 3,
};

inline constexpr std::size_t DDS_MAXIMUM_MIPMAP_COUNT = 0x20;
inline constexpr std::uint32_t DDS_MAGIC = 0x44445320;

struct DDSImage {
    std::vector<std::uint8_t> owned_data;
    std::array<DDSImageLevel, DDS_MAXIMUM_MIPMAP_COUNT> levels;

    bool load(DDSFormat format, std::int32_t width, std::int32_t height, std::int32_t mipmap_count, File* file);

private:
    static std::uint32_t padded_to_block(std::int32_t length);
    static std::int32_t block_compressed_bytes(std::int32_t width, std::int32_t height);
};

struct DDSFile {
    FilePath file_path;
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::int32_t mipmap_count = 0;
    DDSTextureType type = DDSTextureType::none;
    DDSFormat format = DDSFormat::none;
    std::vector<std::unique_ptr<DDSImage>> images;

    FilePath& path() {
        return file_path;
    }

    FilePath const& path() const {
        return file_path;
    }

    DDSFile() = default;
    DDSFile(DDSFile const&) = delete;
    DDSFile& operator=(DDSFile const&) = delete;
    std::int32_t load(File* file);
    bool save(File* file);
    void prepare_images();

    DDSImage const* image(std::size_t index) const {
        auto const count = images.size();
        ASSERT_VECTOR_INDEX(index, count);
        return images[index].get();
    }
    std::int32_t load_contents(File* file);
    bool has_complete_mipmaps() const;

private:
    static std::int32_t fail(std::int32_t code, char const* message);
    static std::int32_t missing_cube_side(std::uint32_t capabilities);
    static void swap_bytes(std::uint8_t* block, std::size_t first, std::size_t second);
    static void flip_color_indices(std::uint8_t* indices, std::int32_t last_row_height);
    static void swap_halfwords(std::uint8_t* block, std::size_t first, std::size_t second);
    static void flip_alpha_indices(std::uint8_t* indices, std::int32_t last_row_height);
    std::int32_t unsupported_pixel_format_failure(std::uint32_t header_flags, std::uint32_t pixel_flags, std::uint32_t four_character_code,
                                                  std::uint32_t bit_count, std::uint32_t depth, std::uint32_t pitch, std::uint32_t red_mask,
                                                  std::uint32_t green_mask, std::uint32_t blue_mask, std::uint32_t alpha_mask) const;
};

bool decode_dds_image(DDSFormat format, BitmapSize const* size, std::uint64_t data_size, std::uint8_t const* data, std::uint8_t* destination);
}
