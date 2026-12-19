#pragma once

#include "engine/bitmap_size.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/opengl/opengl_resources.hpp"
#include "engine/pixel_format.hpp"
#include "engine/renderer_context.hpp"
#include "engine/texture.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace engine::opengl {
struct GLSharedSampler;

struct GLTexture : Texture {
    GLTexture(GLuint const* names, std::int32_t name_count, GLenum target, BitmapSize const* size, PixelFormat format, TextureFlag const* flags,
              std::uint64_t msaa, bool streaming, bool texture_srgb, bool swap_red_and_blue, std::shared_ptr<GLSharedSampler> const* texture_sampler);
    ~GLTexture() override;
    bool map_pixel_buffer(std::int32_t unused_level, MappedPixels* mapped) override;
    void commit_pixel_buffer() override;
    void set_face_pixels(RendererContext* context, void const* pixels, std::int32_t pitch, bool swap_red_and_blue, std::int32_t level,
                         std::int32_t face) override;
    void set_pixels(RendererContext* context, void const* pixels, std::int32_t pitch, std::int32_t level, std::int32_t face) override;
    void advance_texture_name() override;
    void unbind_from_texture_units(RendererContext const* context) const override;
    GLuint texture_name() const override;

    GLuint active_texture_name = 0;
    GLenum texture_target = 0;
    GLuint sampler_name = 0;
    std::array<GLuint, 4> texture_names = {};
    std::shared_ptr<GLSharedSampler> sampler;
    std::array<std::uint64_t, 3> pixel_buffer_sizes = {};
    std::array<GLuint, 3> pixel_buffers = {};
    std::int32_t current_pixel_buffer = 0;
    std::uint8_t texture_name_count = 0;
    std::uint8_t texture_name_cursor = 0;
    bool srgb = false;

    void upload_through_pixel_buffer(std::uint8_t const* pixels, std::int32_t width, std::int32_t height, std::int32_t pitch,
                                     std::int32_t bytes_per_pixel, bool swap_red_and_blue);
    void bind_to_unit(std::int32_t unit, bool with_sampler) const;
};
}
