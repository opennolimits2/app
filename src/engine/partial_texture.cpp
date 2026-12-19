#include "engine/partial_texture.hpp"

#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/log_function.hpp"
#include "engine/render_targets.hpp"
#include "engine/texture.hpp"
#include "engine/texture_image_levels.hpp"
#include "engine/texture_load_options.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <utility>

namespace engine {

namespace {

constexpr std::uint8_t TWO_BYTES_PER_PIXEL = 2;
constexpr std::int32_t BASE_LEVEL = 0;
constexpr std::int32_t EVERY_FACE = -1;

}

PartialTexture::PartialTexture(std::shared_ptr<Texture> const& source, std::uint8_t bytes_per_pixel_count)
    : texture(source), bytes_per_pixel(bytes_per_pixel_count), dirty(true), swaps_red_and_blue(source->swap_red_and_blue) {
    if (bytes_per_pixel_count == 0) {
        return;
    }
    auto const& size = source->size;
    auto const pixel_bytes = static_cast<std::int64_t>(size.width) * size.height * bytes_per_pixel_count + 3;
    memory.resize(static_cast<std::uint64_t>(pixel_bytes) & ~std::uint64_t{3});
}

CountedPartialTexture create_counted_partial_texture(std::shared_ptr<Texture> const& texture) {
    CountedPartialTexture created(new PartialTexture(texture, 4));
    std::atomic_ref{partial_texture_count}.fetch_add(1, std::memory_order_acq_rel);
    return created;
}

void PartialTexture::clear() {
    if (memory.empty()) {
        return;
    }
    auto const& size = texture->size;
    std::fill_n(memory.begin(), static_cast<std::uint64_t>(static_cast<std::int64_t>(size.width) * size.height) * bytes_per_pixel, 0);
    dirty = true;
}

void PartialTexture::flush(RendererContext* context) {
    if (!dirty) {
        return;
    }
    ASSERT(bytes_per_pixel == 4);
    dirty = false;
    auto* const target = texture.get();
    target->set_face_pixels(context, memory.data(), target->size.width * 4, swaps_red_and_blue, BASE_LEVEL, EVERY_FACE);
    target->advance_texture_name();
}

void PartialTexture::flush_two_bytes(RendererContext* context) {
    if (!dirty) {
        return;
    }
    ASSERT(bytes_per_pixel == TWO_BYTES_PER_PIXEL);
    dirty = false;
    auto* const target = texture.get();
    target->set_pixels(context, memory.data(), target->size.width << 1, BASE_LEVEL, EVERY_FACE);
    target->advance_texture_name();
}

void PartialTexture::update_from_memory_two_bytes(std::uint8_t const* pixels, std::int32_t stride, std::int32_t x, std::int32_t y, std::int32_t width,
                                                  std::int32_t height) {
    if (height < 1 || width < 1 || memory.empty()) {
        return;
    }
    ASSERT(bytes_per_pixel == TWO_BYTES_PER_PIXEL);
    auto const& size = texture->size;
    if ((x | y) < 0 || width + x > size.width || height + y > size.height) {
        log_error("Internal error: Invalid PartialTexture::updateFromMem2ub\n");
        return;
    }
    auto const texture_width = static_cast<std::int64_t>(size.width);
    auto* destination = memory.data() + (static_cast<std::int64_t>(y) * texture_width + x) * 2;
    auto const* source = pixels;
    auto const row_bytes = static_cast<std::size_t>(static_cast<std::uint32_t>(width)) * 2;
    for (auto row = static_cast<std::uint32_t>(height); row != 0; --row) {
        std::memcpy(destination, source, row_bytes);
        source += static_cast<std::int64_t>(stride) * 2;
        destination += texture_width * 2;
    }
    dirty = true;
}

void PartialTexture::update_from_memory(std::uint32_t const* pixels, std::int32_t stride, std::int32_t x, std::int32_t y, std::int32_t width,
                                        std::int32_t height, bool swap_red_and_blue) {
    if (height < 1 || width < 1 || memory.empty()) {
        return;
    }
    ASSERT(bytes_per_pixel == 4);
    auto const& size = texture->size;
    if ((x | y) < 0 || width + x > size.width || height + y > size.height) {
        log_error("Internal error: Invalid PartialTexture::updateFromMem4ub\n");
        return;
    }
    dirty = true;
    auto const texture_width = static_cast<std::int64_t>(size.width);
    if (swaps_red_and_blue == swap_red_and_blue) {
        auto* destination = memory.data() + (static_cast<std::int64_t>(y) * texture_width + x) * 4;
        auto const* source = pixels;
        auto const row_bytes = static_cast<std::size_t>(width) * 4;
        for (auto row = static_cast<std::uint32_t>(height); row != 0; --row) {
            std::memcpy(destination, source, row_bytes);
            source += stride;
            destination += texture_width * 4;
        }
        return;
    }
    for (std::int64_t row = 0; row != height; ++row) {
        auto* const destination = memory.data() + ((row + y) * texture_width + x) * 4;
        auto const* const source = pixels + row * stride;
        for (auto column = width - 1; column >= 0; --column) {
            PackedColor const color{.channels = source[column]};
            auto* const texel = destination + column * 4;
            texel[0] = color.blue();
            texel[1] = color.green();
            texel[2] = color.red();
            texel[3] = color.alpha();
        }
    }
}

std::shared_ptr<Texture> create_blank_texture(BitmapSize const* size, PixelFormat format, TextureFlag* flags) {
    *flags |= TextureFlag::streaming;
    TextureImageLevels levels(size->width, size->height, format);
    auto const creation_flags = *flags;
    auto texture = levels.create_texture(&creation_flags, 0);
    return texture;
}

}
