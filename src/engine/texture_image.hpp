#pragma once

#include "engine/bitmap_size.hpp"
#include "engine/pixel_format.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct Texture;

struct TextureImage {
    std::uint64_t data_size = 0;
    std::vector<std::uint8_t> storage;
    std::uint8_t const* referenced_data = nullptr;
    BitmapSize size;
    std::int32_t pitch = 0;
    PixelFormat format = PixelFormat::none;

    TextureImage() = default;
    TextureImage(std::int32_t width, std::int32_t height, PixelFormat image_format) : size{.width = width, .height = height}, format(image_format) {}

    void reset();
    void copy_data(std::uint64_t new_data_size, std::uint8_t const* source);
    void reference_data(std::uint64_t new_data_size, std::uint8_t const* source);

    std::uint8_t* stored_data() const {
        return storage.empty() ? nullptr : const_cast<std::uint8_t*>(storage.data());
    }

    std::uint8_t const* data() const {
        return referenced_data != nullptr ? referenced_data : stored_data();
    }

    std::uint32_t* stored_pixels() const {
        return reinterpret_cast<std::uint32_t*>(stored_data());
    }

    std::uint32_t const* pixels() const {
        return reinterpret_cast<std::uint32_t const*>(data());
    }

    void describe(PixelFormat image_format, std::int32_t width, std::int32_t height, std::int32_t row_pitch) {
        format = image_format;
        size = {.width = width, .height = height};
        pitch = row_pitch;
    }

    void blur_image();
    void fill_image_border(bool fills_color, bool fills_alpha);
};

inline constexpr std::int32_t MAXIMUM_TEXTURE_IMAGE_LEVELS = 32;
inline constexpr std::int32_t CUBE_SIDE_COUNT = 6;

}
