#pragma once

#include "engine/bitmap_size.hpp"
#include "engine/pixel_format.hpp"
#include "engine/texture_flag.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace engine {
struct RendererContext;
struct Texture;

struct PartialTexture {
    std::shared_ptr<Texture> texture;
    std::vector<std::uint8_t> memory;
    std::uint8_t bytes_per_pixel = 0;
    bool dirty = false;
    bool swaps_red_and_blue = false;

    PartialTexture(std::shared_ptr<Texture> const& source, std::uint8_t bytes_per_pixel_count);
    PartialTexture(PartialTexture const&) = delete;
    PartialTexture& operator=(PartialTexture const&) = delete;
    void clear();
    void update_from_memory(std::uint32_t const* pixels, std::int32_t stride, std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height,
                            bool swap_red_and_blue);
    void flush(RendererContext* context);
    void update_from_memory_two_bytes(std::uint8_t const* pixels, std::int32_t stride, std::int32_t x, std::int32_t y, std::int32_t width,
                                      std::int32_t height);
    void flush_two_bytes(RendererContext* context);
};

inline std::int32_t partial_texture_count = 0;

struct CountedPartialTextureDeleter {
    void operator()(PartialTexture* texture) const;
};

using CountedPartialTexture = std::unique_ptr<PartialTexture, CountedPartialTextureDeleter>;

CountedPartialTexture create_counted_partial_texture(std::shared_ptr<Texture> const& texture);

std::shared_ptr<Texture> create_blank_texture(BitmapSize const* size, PixelFormat format, TextureFlag* flags);
CountedPartialTexture create_partial_texture(std::int32_t width, std::int32_t height, std::uint8_t filter, TextureFlag const* flags);
}
