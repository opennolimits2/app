#include "engine/opengl/gl_texture.hpp"

#include "engine/allege.hpp"
#include "engine/graph_tools_bitmap.hpp"
#include "engine/opengl/gl_shared_sampler.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/opengl/opengl_draw.hpp"
#include "engine/opengl/opengl_resources.hpp"
#include "engine/renderer.hpp"
#include "engine/texture.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>

namespace engine::opengl {
namespace {
void activate_texture_unit(std::int32_t unit) {
    auto& active = active_texture_unit();
    if (active == static_cast<GLuint>(unit)) {
        return;
    }
    active = static_cast<GLuint>(unit);
    glActiveTexture(static_cast<GLenum>(unit) + GL_TEXTURE0);
}
}

void GLTexture::bind_to_unit(std::int32_t unit, bool with_sampler) const {
    auto const name = active_texture_name;
    auto const target = texture_target;
    auto& binding = texture_units()[static_cast<std::size_t>(unit)];
    if (with_sampler) {
        auto const wanted_sampler = sampler_name;
        if (binding.sampler != wanted_sampler) {
            binding.sampler = wanted_sampler;
            glBindSampler(static_cast<GLuint>(unit), wanted_sampler);
        }
    }
    if (binding.target != target) {
        activate_texture_unit(unit);
        if (binding.target != 0) {
            glBindTexture(binding.target, 0);
        }
        binding.target = target;
    } else {
        if (binding.texture == name) {
            return;
        }
        activate_texture_unit(unit);
    }
    binding.texture = name;
    glBindTexture(target, name);
    ++texture_bind_count;
}

GLuint GLTexture::texture_name() const {
    return active_texture_name;
}

void GLTexture::unbind_from_texture_units(RendererContext const*) const {
    for (std::size_t index = 0; index < texture_name_count; ++index) {
        auto const name = texture_names[index];
        if (name != 0) {
            unbind_texture(name);
        }
    }
}

void GLTexture::advance_texture_name() {
    auto const cursor = texture_name_cursor;
    active_texture_name = texture_names.data()[cursor];
    auto const next = static_cast<std::uint8_t>(cursor + 1);
    texture_name_cursor = texture_name_count == next ? std::uint8_t{0} : next;
}

void GLTexture::upload_through_pixel_buffer(std::uint8_t const* pixels, std::int32_t width, std::int32_t height, std::int32_t pitch,
                                            std::int32_t bytes_per_pixel, bool swap_red_and_blue) {
    auto const buffer_index = static_cast<std::size_t>(current_pixel_buffer);
    auto const buffer = pixel_buffers.data()[buffer_index];
    ASSERT(buffer != 0);
    auto const row_bytes = bytes_per_pixel * width;
    auto const size = std::int64_t{row_bytes * height};
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, buffer);
    auto const reserve = [&] {
        auto& reserved = pixel_buffer_sizes.data()[buffer_index];
        if (reserved < static_cast<std::uint64_t>(size)) {
            reserved = static_cast<std::uint64_t>(size);
            glBufferData(GL_PIXEL_UNPACK_BUFFER, size, nullptr, GL_STREAM_DRAW);
        }
    };
    if (bytes_per_pixel == 4 && swap_red_and_blue) {
        reserve();
        auto* mapped = static_cast<std::uint32_t*>(glMapBuffer(GL_PIXEL_UNPACK_BUFFER, GL_WRITE_ONLY));
        if (mapped == nullptr) {
            return;
        }
        if (height >= 1 && width >= 1) {
            auto const* row = pixels;
            for (std::int32_t line = 0; line < height; ++line) {
                for (std::int32_t column = 0; column < width; ++column) {
                    std::uint32_t pixel = 0;
                    std::memcpy(&pixel, row + std::int64_t{column} * 4, sizeof(pixel));
                    *mapped++ = (pixel & 0xff00ff00) | ((pixel & 0xff) << 16) | ((pixel >> 16) & 0xff);
                }
                row += pitch;
            }
        }
        glUnmapBuffer(GL_PIXEL_UNPACK_BUFFER);
        return;
    }
    auto const* renderer = OpenGLRenderer::instance();
    auto const apple = renderer != nullptr && renderer->capabilities.vendor_id == Vendor::apple;
    if (!apple && row_bytes == pitch) {
        pixel_buffer_sizes.data()[buffer_index] = static_cast<std::uint64_t>(size);
        glBufferData(GL_PIXEL_UNPACK_BUFFER, size, pixels, GL_STREAM_DRAW);
        return;
    }
    reserve();
    auto* mapped = static_cast<std::uint8_t*>(glMapBuffer(GL_PIXEL_UNPACK_BUFFER, GL_WRITE_ONLY));
    if (mapped == nullptr) {
        return;
    }
    if (row_bytes == pitch) {
        std::memcpy(mapped, pixels, static_cast<std::size_t>(size));
    } else if (height >= 1) {
        auto const* row = pixels;
        for (auto remaining = height; remaining != 0; --remaining) {
            std::memcpy(mapped, row, static_cast<std::size_t>(std::int64_t{row_bytes}));
            mapped += row_bytes;
            row += pitch;
        }
    }
    glUnmapBuffer(GL_PIXEL_UNPACK_BUFFER);
}

bool GLTexture::map_pixel_buffer(std::int32_t, MappedPixels* mapped) {
    Texture const& base = *this;
    std::uint32_t pixel_bytes = 0;
    switch (base.format) {
    case PixelFormat::r8:
        pixel_bytes = 1;
        break;
    case PixelFormat::rg8:
    case PixelFormat::r16:
        pixel_bytes = 2;
        break;
    case PixelFormat::r32_float:
        pixel_bytes = 4;
        break;
    case PixelFormat::rgba32_float:
        pixel_bytes = 16;
        break;
    default:
        ASSERT(false);
    }
    ASSERT(texture_target == GL_TEXTURE_2D);
    auto const buffer_index = static_cast<std::size_t>(current_pixel_buffer);
    auto const buffer = pixel_buffers.data()[buffer_index];
    ASSERT(buffer != 0);
    auto const row_bytes = std::int64_t{base.size.width} * std::int64_t{pixel_bytes};
    auto const size = std::int64_t{base.size.height} * std::int64_t{static_cast<std::int32_t>(row_bytes)};
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, buffer);
    auto& reserved = pixel_buffer_sizes.data()[buffer_index];
    if (reserved < static_cast<std::uint64_t>(size)) {
        reserved = static_cast<std::uint64_t>(size);
        glBufferData(GL_PIXEL_UNPACK_BUFFER, size, nullptr, GL_STREAM_DRAW);
    }
    mapped->pixels = glMapBuffer(GL_PIXEL_UNPACK_BUFFER, GL_WRITE_ONLY);
    mapped->row_bytes = row_bytes;
    return true;
}

void GLTexture::commit_pixel_buffer() {
    constexpr std::int32_t PIXEL_BUFFER_COUNT = 3;
    ASSERT(texture_target == GL_TEXTURE_2D);
    Texture const& base = *this;
    GLenum pixel_format = GL_RED;
    std::int32_t alignment = 1;
    GLenum pixel_type = GL_UNSIGNED_BYTE;
    switch (base.format) {
    case PixelFormat::r8:
        break;
    case PixelFormat::rg8:
        pixel_format = GL_RG;
        alignment = 2;
        break;
    case PixelFormat::r16:
        alignment = 2;
        pixel_type = GL_UNSIGNED_SHORT;
        break;
    case PixelFormat::r32_float:
        alignment = 4;
        pixel_type = GL_FLOAT;
        break;
    case PixelFormat::rgba32_float:
        pixel_format = GL_RGBA;
        alignment = 4;
        pixel_type = GL_FLOAT;
        break;
    default:
        ASSERT(false);
    }
    glUnmapBuffer(GL_PIXEL_UNPACK_BUFFER);
    unbind_texture_unit(0);
    if (active_texture_unit() != 0) {
        active_texture_unit() = 0;
        glActiveTexture(GL_TEXTURE0);
    }
    if (unpack_alignment_cache() != alignment) {
        unpack_alignment_cache() = alignment;
        glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
    }
    if (unpack_row_length_cache != 0) {
        unpack_row_length_cache = 0;
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    }
    glBindTexture(GL_TEXTURE_2D, texture_names[texture_name_cursor]);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, base.size.width, base.size.height, pixel_format, pixel_type, nullptr);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    current_pixel_buffer = current_pixel_buffer + 1 == PIXEL_BUFFER_COUNT ? 0 : current_pixel_buffer + 1;
}

void GLTexture::set_face_pixels(RendererContext*, void const* pixels, std::int32_t pitch, bool swap_red_and_blue, std::int32_t level,
                                std::int32_t face) {
    constexpr std::int32_t ALIGNED_ROWS = 4;
    constexpr std::int32_t PIXEL_BUFFER_COUNT = 3;
    ASSERT(pitch != 0);
    ASSERT((pitch & 3) == 0);
    Texture const& base = *this;
    auto width = base.size.width;
    auto height = base.size.height;
    for (std::int32_t step = 0; step < level; ++step) {
        width = width > 1 ? width >> 1 : 1;
        height = height > 1 ? height >> 1 : 1;
    }
    auto const target = texture_target;
    GLenum face_target = GL_TEXTURE_2D;
    if (has_flag(base.flags, TextureFlag::cube_map)) {
        ASSERT(target == GL_TEXTURE_CUBE_MAP);
        face_target = GL_TEXTURE_CUBE_MAP_POSITIVE_X + static_cast<GLenum>(face);
    } else {
        ASSERT(target == GL_TEXTURE_2D);
    }
    upload_through_pixel_buffer(static_cast<std::uint8_t const*>(pixels), width, height, pitch, 4, swap_red_and_blue);
    unbind_texture_unit(0);
    if (active_texture_unit() != 0) {
        active_texture_unit() = 0;
        glActiveTexture(GL_TEXTURE0);
    }
    if (unpack_alignment_cache() != ALIGNED_ROWS) {
        unpack_alignment_cache() = ALIGNED_ROWS;
        glPixelStorei(GL_UNPACK_ALIGNMENT, ALIGNED_ROWS);
    }
    if (unpack_row_length_cache != 0) {
        unpack_row_length_cache = 0;
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    }
    glBindTexture(target, texture_names[texture_name_cursor]);
    glTexSubImage2D(face_target, level, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glBindTexture(target, 0);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    current_pixel_buffer = current_pixel_buffer + 1 == PIXEL_BUFFER_COUNT ? 0 : current_pixel_buffer + 1;
}

void GLTexture::set_pixels(RendererContext*, void const* pixels, std::int32_t pitch, std::int32_t level, std::int32_t face) {
    constexpr std::int32_t PIXEL_BUFFER_COUNT = 3;
    ASSERT(pitch != 0);
    Texture const& base = *this;
    auto width = base.size.width;
    auto height = base.size.height;
    for (std::int32_t step = 0; step < level; ++step) {
        width = width > 1 ? width >> 1 : 1;
        height = height > 1 ? height >> 1 : 1;
    }
    auto const pixel_address = reinterpret_cast<std::uintptr_t>(pixels);
    std::int32_t alignment = 0;
    std::int32_t bytes_per_pixel = 0;
    GLenum pixel_format = 0;
    GLenum pixel_type = 0;
    switch (base.format) {
    case PixelFormat::r8:
        alignment = ((width | pitch) & 3) == 0 && (pixel_address & 3) == 0 ? 4 : 1;
        bytes_per_pixel = 1;
        pixel_type = GL_UNSIGNED_BYTE;
        pixel_format = GL_RED;
        break;
    case PixelFormat::rg8:
        alignment = ((width & 1) | (pitch & 3)) == 0 && (pixel_address & 3) == 0 ? 4 : 2;
        bytes_per_pixel = 2;
        ASSERT((pitch & 1) == 0);
        pixel_type = GL_UNSIGNED_BYTE;
        pixel_format = GL_RG;
        break;
    case PixelFormat::r16:
        alignment = ((width & 1) | (pitch & 3)) == 0 && (pixel_address & 3) == 0 ? 4 : 2;
        bytes_per_pixel = 2;
        ASSERT((pitch & 1) == 0);
        pixel_type = GL_UNSIGNED_SHORT;
        pixel_format = GL_RED;
        break;
    case PixelFormat::r32_float:
        ASSERT((pitch & 3) == 0);
        alignment = 4;
        bytes_per_pixel = 4;
        pixel_type = GL_FLOAT;
        pixel_format = GL_RED;
        break;
    case PixelFormat::rgba32_float:
        ASSERT((pitch & 0xf) == 0);
        alignment = 4;
        bytes_per_pixel = 16;
        pixel_type = GL_FLOAT;
        pixel_format = GL_RGBA;
        break;
    default:
        ASSERT(false);
    }
    auto const target = texture_target;
    GLenum face_target = GL_TEXTURE_2D;
    if (has_flag(base.flags, TextureFlag::cube_map)) {
        ASSERT(target == GL_TEXTURE_CUBE_MAP);
        face_target = GL_TEXTURE_CUBE_MAP_POSITIVE_X + static_cast<GLenum>(face);
    } else {
        ASSERT(target == GL_TEXTURE_2D);
    }
    upload_through_pixel_buffer(static_cast<std::uint8_t const*>(pixels), width, height, pitch, bytes_per_pixel, false);
    unbind_texture_unit(0);
    if (active_texture_unit() != 0) {
        active_texture_unit() = 0;
        glActiveTexture(GL_TEXTURE0);
    }
    if (unpack_alignment_cache() != alignment) {
        unpack_alignment_cache() = alignment;
        glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
    }
    if (unpack_row_length_cache != 0) {
        unpack_row_length_cache = 0;
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    }
    glBindTexture(target, texture_names[texture_name_cursor]);
    glTexSubImage2D(face_target, level, 0, 0, width, height, pixel_format, pixel_type, nullptr);
    glBindTexture(target, 0);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    current_pixel_buffer = current_pixel_buffer + 1 == PIXEL_BUFFER_COUNT ? 0 : current_pixel_buffer + 1;
}

namespace {
constexpr std::int32_t MAXIMUM_TEXTURE_NAMES = 3;
}

GLTexture::GLTexture(GLuint const* names, std::int32_t name_count, GLenum target, BitmapSize const* size, PixelFormat format, TextureFlag const* flags,
                     std::uint64_t msaa, bool streaming, bool texture_srgb, bool swap_red_and_blue, std::shared_ptr<GLSharedSampler> const* texture_sampler)
    : Texture(size, format, flags, static_cast<std::uint8_t>(msaa), swap_red_and_blue), sampler(*texture_sampler) {
    auto const count = static_cast<std::uint8_t>(std::min(name_count, MAXIMUM_TEXTURE_NAMES));
    texture_name_count = count;
    for (std::uint8_t index = 0; index < count; ++index) {
        texture_names[index] = names[index];
    }
    for (std::uint8_t index = count; index < MAXIMUM_TEXTURE_NAMES; ++index) {
        texture_names[index] = 0;
    }
    texture_name_cursor = static_cast<std::uint8_t>(count > 1);
    active_texture_name = texture_names[0];
    texture_target = target;
    srgb = texture_srgb;
    sampler_name = sampler != nullptr ? sampler->sampler_name : 0;
    pixel_buffer_sizes = {};
    pixel_buffers = {};
    current_pixel_buffer = 0;
    if (streaming) {
        glGenBuffers(GL_LINE_STRIP, pixel_buffers.data());
    }
}

GLTexture::~GLTexture() {
    bool locked = false;
    auto* const context = RendererContext::acquire(OpenGLRenderer::instance(), &locked);
    for (std::size_t index = 0; index < texture_name_count; ++index) {
        auto& name = texture_names[index];
        if (name == 0) {
            continue;
        }
        unbind_texture(name);
        glDeleteTextures(1, &name);
        name = 0;
    }
    texture_name_count = 0;
    texture_name_cursor = 0;
    active_texture_name = 0;
    sampler.reset();
    for (auto& buffer : pixel_buffers) {
        if (buffer == 0) {
            continue;
        }
        glDeleteBuffers(1, &buffer);
        buffer = 0;
    }
    context->release(locked);
}
}
