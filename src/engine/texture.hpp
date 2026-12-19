#pragma once

#include "engine/bitmap_size.hpp"
#include "engine/mapped_pixels.hpp"
#include "engine/pixel_format.hpp"
#include "engine/shared_resource.hpp"
#include "engine/texture_extra_data.hpp"
#include "engine/texture_flag.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct RendererContext;

struct Texture : SharedResource {
    Texture(BitmapSize const* texture_size, PixelFormat texture_format, TextureFlag const* texture_flags, std::uint8_t texture_msaa,
            bool swaps_red_and_blue);
    ~Texture() override;
    virtual bool map_pixel_buffer(std::int32_t level, MappedPixels* mapped) = 0;
    virtual void commit_pixel_buffer() = 0;
    virtual void set_face_pixels(RendererContext* context, void const* pixels, std::int32_t pitch, bool blue_first, std::int32_t level,
                                 std::int32_t face) = 0;
    virtual void set_pixels(RendererContext* context, void const* pixels, std::int32_t pitch, std::int32_t level, std::int32_t face) = 0;
    virtual void advance_texture_name() = 0;
    virtual void unbind_from_texture_units(RendererContext const* context) const = 0;
    virtual void discard();
    virtual void* native_texture_handle() const;
    virtual std::uint32_t texture_name() const;

    std::vector<std::unique_ptr<TextureExtraData>> extra_data;
    BitmapSize size;
    TextureFlag flags = {};
    std::uint8_t msaa = 0;
    PixelFormat format = PixelFormat::none;
    std::uint8_t level_count = 0;
    bool swap_red_and_blue = false;

    void add_extra_data(std::unique_ptr<TextureExtraData> data);
    std::uint32_t has_stencil() const;

};

std::int64_t texture_byte_size(std::int32_t width, std::int32_t height, PixelFormat format, std::uint8_t msaa);
inline std::int64_t texture_memory = 0;
}
