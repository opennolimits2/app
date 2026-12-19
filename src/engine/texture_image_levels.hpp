#pragma once

#include "engine/bitmap_size.hpp"
#include "engine/pixel_format.hpp"
#include "engine/texture_flag.hpp"
#include "engine/texture_image.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct Texture;

struct TextureImageLevels {
    std::array<std::unique_ptr<TextureImage>, MAXIMUM_TEXTURE_IMAGE_LEVELS> levels;
    std::int32_t count = 0;

    TextureImageLevels() = default;
    TextureImageLevels(std::int32_t width, std::int32_t height, PixelFormat image_format);
    void clear();
    void add(std::unique_ptr<TextureImage> image);
    void remove(std::int32_t index);
    PixelFormat level_format(std::int32_t index) const;
    BitmapSize level_size(std::int32_t index) const;
    void scale_single_dds_level(BitmapSize selected_size);
    std::shared_ptr<Texture> create_texture(TextureFlag const* flags, std::uint8_t msaa);
    static void fill_cube_faces(TextureImageLevels* faces, std::int32_t size, PixelFormat format, TextureFlag flags);
    static std::shared_ptr<Texture> create_cube_texture(TextureImageLevels* faces, TextureFlag* flags);
};
}
