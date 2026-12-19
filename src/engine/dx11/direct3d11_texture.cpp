#include "engine/dx11/direct3d11_texture.hpp"

#include "engine/allege.hpp"
#include "engine/dx11/direct3d11_renderer.hpp"
#include "engine/log_function.hpp"
#include "engine/renderer_context_lock.hpp"

#include <cstring>
#include <utility>

namespace engine::dx11 {

UINT Direct3D11Texture::subresource_index(std::int32_t level, std::int32_t face, UINT mip_levels) {
    if (face < 0 && level < 1) {
        return 0;
    }
    auto const side = face < 0 ? 0u : static_cast<UINT>(face);
    return side * mip_levels + static_cast<UINT>(level);
}

void Direct3D11Texture::level_extent(std::uint32_t width, std::uint32_t height, std::int32_t level, std::uint32_t* level_width,
                                     std::uint32_t* level_height) {
    for (std::int32_t index = 0; index < level; ++index) {
        width = (width >> 1) != 0 ? width >> 1 : 1;
        height = (height >> 1) != 0 ? height >> 1 : 1;
    }
    *level_width = width;
    *level_height = height;
}

Direct3D11Texture::Direct3D11Texture(BitmapSize const* texture_size, PixelFormat texture_format, TextureFlag const* texture_flags,
                                     std::uint8_t texture_msaa, D3D11_TEXTURE2D_DESC const& texture_description, ID3D11Texture2D* texture_resource,
                                     std::shared_ptr<Direct3D11SharedSamplerState> texture_sampler, ID3D11ShaderResourceView* view,
                                     std::array<Microsoft::WRL::ComPtr<ID3D11Texture2D>, STAGING_TEXTURE_COUNT> const& staging, bool swaps_red_and_blue)
    : Texture(texture_size, texture_format, texture_flags, texture_msaa, swaps_red_and_blue), texture(texture_resource),
      shader_resource_view(view), sampler(std::move(texture_sampler)), description(texture_description) {
    render_target = (description.BindFlags & D3D11_BIND_RENDER_TARGET) != 0;
    depth_stencil = (description.BindFlags & D3D11_BIND_DEPTH_STENCIL) != 0;
    dynamic = description.Usage == D3D11_USAGE_DYNAMIC;
    discardable = description.Usage == D3D11_USAGE_DEFAULT || description.Usage == D3D11_USAGE_DYNAMIC;
    staged = true;
    for (std::size_t index = 0; index < STAGING_TEXTURE_COUNT; ++index) {
        staging_textures[index] = staging[index];
        staged = staged && staging_textures[index] != nullptr;
    }
}

Direct3D11Texture::~Direct3D11Texture() {
    auto* const renderer = Direct3D11Renderer::instance();
    if (renderer == nullptr) {
        return;
    }
    RendererContextLock const context_lock(renderer);
    renderer->context.unbind_shader_resource(shader_resource_view.Get());
}

bool Direct3D11Texture::map_pixel_buffer(std::int32_t, MappedPixels* mapped) {
    auto* const device_context = Direct3D11Renderer::instance()->device_context.Get();
    D3D11_MAPPED_SUBRESOURCE resource = {};
    if (staged) {
        if (device_context->Map(staging_textures[static_cast<std::size_t>(staging_index)].Get(), 0, D3D11_MAP_WRITE, 0, &resource) != S_OK) {
            return false;
        }
    } else {
        if (!dynamic) {
            log_warning("mapUpdate: not implemented dynamic texture type\n");
            return false;
        }
        if (device_context->Map(texture.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &resource) != S_OK) {
            log_warning("Cannot map texture (write_discard)\n");
            return false;
        }
    }
    mapped->pixels = resource.pData;
    mapped->row_bytes = resource.RowPitch;
    return true;
}

void Direct3D11Texture::commit_pixel_buffer() {
    auto* const device_context = Direct3D11Renderer::instance()->device_context.Get();
    if (staged) {
        device_context->Unmap(staging_textures[static_cast<std::size_t>(staging_index)].Get(), 0);
        return;
    }
    if (dynamic) {
        device_context->Unmap(texture.Get(), 0);
    }
}

void Direct3D11Texture::copy_pixels_swapping_red_and_blue(bool swap, D3D11_MAPPED_SUBRESOURCE const& mapped, void const* pixels, std::int32_t pitch,
                                                          std::uint32_t width, std::uint32_t height) {
    auto* const destination = static_cast<std::uint8_t*>(mapped.pData);
    auto const* source = static_cast<std::uint8_t const*>(pixels);
    auto const row_bytes = width * 4;
    if (!swap) {
        if (row_bytes == static_cast<std::uint32_t>(pitch) && mapped.RowPitch == static_cast<UINT>(pitch)) {
            std::memcpy(destination, source, static_cast<std::size_t>(row_bytes) * height);
            return;
        }
        for (std::uint32_t row = 0; row < height; ++row) {
            std::memcpy(destination + static_cast<std::size_t>(row) * mapped.RowPitch, source, row_bytes);
            source += pitch;
        }
        return;
    }
    for (std::uint32_t row = 0; row < height; ++row) {
        auto* target = destination + static_cast<std::size_t>(row) * mapped.RowPitch;
        for (std::uint32_t column = 0; column < width; ++column) {
            auto const* const pixel = source + static_cast<std::size_t>(column) * 4;
            target[0] = pixel[2];
            target[1] = pixel[1];
            target[2] = pixel[0];
            target[3] = pixel[3];
            target += 4;
        }
        source += pitch;
    }
}

void Direct3D11Texture::copy_pixel_rows(D3D11_MAPPED_SUBRESOURCE const& mapped, void const* pixels, std::int32_t pitch, std::uint32_t row_bytes,
                                        std::uint32_t height) {
    auto* const destination = static_cast<std::uint8_t*>(mapped.pData);
    auto const* source = static_cast<std::uint8_t const*>(pixels);
    if (mapped.RowPitch == static_cast<UINT>(pitch) && static_cast<std::uint32_t>(pitch) == row_bytes) {
        std::memcpy(destination, source, static_cast<std::size_t>(row_bytes) * height);
        return;
    }
    for (std::uint32_t row = 0; row < height; ++row) {
        std::memcpy(destination + static_cast<std::size_t>(row) * mapped.RowPitch, source, row_bytes);
        source += pitch;
    }
}

void Direct3D11Texture::set_face_pixels(RendererContext*, void const* pixels, std::int32_t pitch, bool blue_first, std::int32_t level,
                                        std::int32_t face) {
    ASSERT(pitch != 0);
    ASSERT((pitch & 3) == 0);
    auto const swap = blue_first != swap_red_and_blue;
    if (!has_flag(flags, TextureFlag::cube_map)) {
        ASSERT(face == -1);
    } else {
        ASSERT(face >= 0 && face < 6);
    }
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    level_extent(static_cast<std::uint32_t>(size.width), static_cast<std::uint32_t>(size.height), level, &width, &height);
    auto const subresource = subresource_index(level, face, description.MipLevels);
    auto* const device_context = Direct3D11Renderer::instance()->device_context.Get();
    D3D11_MAPPED_SUBRESOURCE mapped = {};
    if (staged) {
        auto* const staging = staging_textures[static_cast<std::size_t>(staging_index)].Get();
        if (device_context->Map(staging, subresource, D3D11_MAP_WRITE, 0, &mapped) != S_OK) {
            log_warning("Cannot map staging texture (full update 4ub)\n");
            return;
        }
        copy_pixels_swapping_red_and_blue(swap, mapped, pixels, pitch, width, height);
        device_context->Unmap(staging, subresource);
        return;
    }
    if (!dynamic) {
        D3D11_BOX const box = {.left = 0, .top = 0, .front = 0, .right = width, .bottom = height, .back = 1};
        device_context->UpdateSubresource(texture.Get(), subresource, &box, pixels, static_cast<UINT>(pitch), 0);
        return;
    }
    if (device_context->Map(texture.Get(), subresource, D3D11_MAP_WRITE_DISCARD, 0, &mapped) != S_OK) {
        log_warning("Cannot map texture (write_discard)\n");
        return;
    }
    copy_pixels_swapping_red_and_blue(swap, mapped, pixels, pitch, width, height);
    device_context->Unmap(texture.Get(), subresource);
}

void Direct3D11Texture::set_pixels(RendererContext*, void const* pixels, std::int32_t pitch, std::int32_t level, std::int32_t face) {
    ASSERT(pitch != 0);
    std::uint32_t bytes_per_pixel = 0;
    switch (format) {
    case PixelFormat::r8:
        bytes_per_pixel = 1;
        break;
    case PixelFormat::rg8:
    case PixelFormat::r16:
        bytes_per_pixel = 2;
        ASSERT((pitch & 1) == 0);
        break;
    case PixelFormat::r32_float:
        bytes_per_pixel = 4;
        ASSERT((pitch & 3) == 0);
        break;
    case PixelFormat::rg32_float:
        bytes_per_pixel = 8;
        ASSERT((pitch & 7) == 0);
        break;
    case PixelFormat::rgba32_float:
        bytes_per_pixel = 0x10;
        ASSERT((pitch & 15) == 0);
        break;
    default:
        log_error("Internal error: updateFromMem with unsupported format\n");
        return;
    }
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    level_extent(static_cast<std::uint32_t>(size.width), static_cast<std::uint32_t>(size.height), level, &width, &height);
    auto const subresource = subresource_index(level, face, description.MipLevels);
    auto* const device_context = Direct3D11Renderer::instance()->device_context.Get();
    D3D11_MAPPED_SUBRESOURCE mapped = {};
    if (staged) {
        auto* const staging = staging_textures[static_cast<std::size_t>(staging_index)].Get();
        if (device_context->Map(staging, subresource, D3D11_MAP_WRITE, 0, &mapped) != S_OK) {
            leveled_log()(LogLevel::warning, "%s\n", "Cannot map staging texture (full update)");
            return;
        }
        copy_pixel_rows(mapped, pixels, pitch, bytes_per_pixel * width, height);
        device_context->Unmap(staging, subresource);
        return;
    }
    if (!dynamic) {
        D3D11_BOX const box = {.left = 0, .top = 0, .front = 0, .right = width, .bottom = height, .back = 1};
        device_context->UpdateSubresource(texture.Get(), subresource, &box, pixels, static_cast<UINT>(pitch), 0);
        return;
    }
    if (device_context->Map(texture.Get(), subresource, D3D11_MAP_WRITE_DISCARD, 0, &mapped) != S_OK) {
        leveled_log()(LogLevel::warning, "%s\n", "Cannot map texture (write_discard)");
        return;
    }
    copy_pixel_rows(mapped, pixels, pitch, bytes_per_pixel * width, height);
    device_context->Unmap(texture.Get(), subresource);
}

void Direct3D11Texture::advance_texture_name() {
    if (!staged) {
        return;
    }
    auto* const source = staging_textures[static_cast<std::size_t>(staging_index)].Get();
    ++staging_index;
    if (staging_index == static_cast<std::int32_t>(STAGING_TEXTURE_COUNT)) {
        staging_index = 0;
    }
    Direct3D11Renderer::instance()->device_context->CopyResource(texture.Get(), source);
}

void Direct3D11Texture::unbind_from_texture_units(RendererContext const*) const {
    Direct3D11Renderer::instance()->context.unbind_shader_resource(shader_resource_view.Get());
}

void Direct3D11Texture::discard() {
    auto* const renderer = Direct3D11Renderer::instance();
    if (!discardable || !renderer->supports_discard() || texture == nullptr) {
        return;
    }
    renderer->device_context1->DiscardResource(texture.Get());
}

void* Direct3D11Texture::native_texture_handle() const {
    return texture.Get();
}

}
