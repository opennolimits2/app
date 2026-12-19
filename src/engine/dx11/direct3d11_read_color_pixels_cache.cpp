#include "engine/dx11/direct3d11_read_color_pixels_cache.hpp"

#include "engine/allege.hpp"
#include "engine/dx11/direct3d11_frame_buffer.hpp"
#include "engine/dx11/direct3d11_renderer.hpp"
#include "engine/dx11/direct3d11_result.hpp"
#include "engine/log_function.hpp"

#include <cstring>
#include <mutex>

namespace engine::dx11 {

Direct3D11ReadColorPixelsCache::Direct3D11ReadColorPixelsCache() = default;

Direct3D11ReadColorPixelsCache::~Direct3D11ReadColorPixelsCache() = default;

ID3D11Texture2D* Direct3D11ReadColorPixelsCache::ensure_staging_texture(DXGI_FORMAT format, std::int32_t staging_width, std::int32_t staging_height) {
    if (staging_format == format && width == staging_width && height == staging_height) {
        return staging_texture.Get();
    }
    if (staging_texture != nullptr) {
        staging_texture.Reset();
        staging_format = DXGI_FORMAT_UNKNOWN;
        width = 0;
        height = 0;
    }
    auto* const device = Direct3D11Renderer::instance()->device.Get();
    D3D11_TEXTURE2D_DESC const description = {
        .Width = static_cast<UINT>(staging_width),
        .Height = static_cast<UINT>(staging_height),
        .MipLevels = 1,
        .ArraySize = 1,
        .Format = format,
        .SampleDesc = {.Count = 1, .Quality = 0},
        .Usage = D3D11_USAGE_STAGING,
        .BindFlags = 0,
        .CPUAccessFlags = D3D11_CPU_ACCESS_READ,
        .MiscFlags = 0,
    };
    HRESULT result = S_OK;
    {
        std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
        result = device->CreateTexture2D(&description, nullptr, staging_texture.GetAddressOf());
    }
    Direct3D11Result::check(device, result, "readColorPixels: cannot create staging texture");
    staging_format = format;
    width = staging_width;
    height = staging_height;
    return staging_texture.Get();
}

bool Direct3D11ReadColorPixelsCache::start_read(RendererContext* context, FrameBuffer* frame_buffer, std::uint32_t attachment,
                                                ViewportRectangle const* viewport, PixelFormat format, bool asynchronous) {
    auto* const renderer = Direct3D11Renderer::instance();
    auto* const device = renderer->device.Get();
    auto* const device_context = static_cast<Direct3D11RendererContext*>(context)->device_context.Get();
    start_read_result = StartReadResult::failure;
    auto const read_width = viewport->width;
    auto const read_height = viewport->height;
    if (read_width < 1 || read_height < 1 || attachment >= Direct3D11FrameBuffer::COLOR_ATTACHMENT_COUNT) {
        return false;
    }
    ID3D11RenderTargetView* view = nullptr;
    if (frame_buffer == nullptr) {
        if (attachment != 0) {
            return false;
        }
        view = renderer->default_render_target_view.Get();
    } else {
        view = static_cast<Direct3D11FrameBuffer*>(frame_buffer)->render_target_views[attachment].Get();
    }
    if (view == nullptr) {
        log_warning("readColorPixels: no render target view for target %d\n", attachment);
        return false;
    }
    Microsoft::WRL::ComPtr<ID3D11Resource> resource;
    view->GetResource(resource.GetAddressOf());
    if (resource == nullptr) {
        leveled_log()(LogLevel::warning, "%s\n", "readColorPixels: no resource");
        return false;
    }
    Microsoft::WRL::ComPtr<ID3D11Texture2D> source;
    resource.As(&source);
    if (source == nullptr) {
        leveled_log()(LogLevel::warning, "%s\n", "readColorPixels: not a texture2d");
        return false;
    }
    D3D11_TEXTURE2D_DESC description = {};
    source->GetDesc(&description);
    if (description.Usage != D3D11_USAGE_DEFAULT) {
        log_warning("readColorPixels: unsupported usage\n");
        return false;
    }
    if (asynchronous && event_query == nullptr) {
        renderer->create_event_query(event_query);
    }
    Microsoft::WRL::ComPtr<ID3D11Texture2D> resolved;
    if (description.SampleDesc.Count != 1) {
        auto resolve_description = description;
        resolve_description.SampleDesc = {.Count = 1, .Quality = 0};
        HRESULT result = S_OK;
        {
            std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
            result = device->CreateTexture2D(&resolve_description, nullptr, resolved.GetAddressOf());
        }
        Direct3D11Result::check(device, result, "readColorPixels: cannot create resolve texture");
        device_context->ResolveSubresource(resolved.Get(), 0, source.Get(), 0, description.Format);
    }
    auto const top = static_cast<std::int32_t>(description.Height) - viewport->y - read_height;
    D3D11_BOX const box = {
        .left = static_cast<UINT>(viewport->x),
        .top = static_cast<UINT>(top),
        .front = 0,
        .right = static_cast<UINT>(viewport->x + read_width),
        .bottom = static_cast<UINT>(top + read_height),
        .back = 1,
    };
    if (box.bottom > description.Height || box.right > description.Width) {
        leveled_log()(LogLevel::error, "%s\n", "readColorPixels: viewport out of range");
        return false;
    }
    auto* const staging = ensure_staging_texture(description.Format, read_width, read_height);
    device_context->CopySubresourceRegion(staging, 0, 0, 0, 0, resolved != nullptr ? resolved.Get() : source.Get(), 0, &box);
    if (asynchronous) {
        device_context->End(event_query.Get());
    }
    destination_format = format;
    start_read_result = asynchronous ? StartReadResult::pending : StartReadResult::finished;
    return true;
}

bool Direct3D11ReadColorPixelsCache::is_read_complete() const {
    if (start_read_result == StartReadResult::failure || event_query == nullptr) {
        return false;
    }
    auto* const device_context = Direct3D11Renderer::instance()->device_context.Get();
    return device_context->GetData(event_query.Get(), nullptr, 0, 0) == S_OK;
}

void Direct3D11ReadColorPixelsCache::copy_pixel_rows(std::uint32_t bytes_per_pixel, bool top_down, std::int32_t row_width, std::int32_t row_count,
                                                     std::uint8_t const* source, std::uint32_t pitch, std::uint8_t* destination) {
    auto const row_bytes = static_cast<std::size_t>(row_width) * bytes_per_pixel;
    for (std::int32_t row = 0; row < row_count; ++row) {
        auto const target_row = top_down ? row : row_count - 1 - row;
        std::memcpy(destination + static_cast<std::size_t>(target_row) * row_bytes, source, row_bytes);
        source += pitch;
    }
}

void Direct3D11ReadColorPixelsCache::copy_pixel_rows_swapping_red_and_blue(bool source_bgra, bool destination_bgra, bool top_down, std::int32_t row_width,
                                                                          std::int32_t row_count, std::uint8_t const* source, std::uint32_t pitch,
                                                                          std::uint8_t* destination) {
    if (source_bgra == destination_bgra) {
        copy_pixel_rows(4, top_down, row_width, row_count, source, pitch, destination);
        return;
    }
    auto const row_bytes = static_cast<std::size_t>(row_width) * 4;
    for (std::int32_t row = 0; row < row_count; ++row) {
        auto const target_row = top_down ? row : row_count - 1 - row;
        auto* target = destination + static_cast<std::size_t>(target_row) * row_bytes;
        for (std::int32_t column = 0; column < row_width; ++column) {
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

bool Direct3D11ReadColorPixelsCache::finish_read(void const*, bool flip_vertically, void* destination) {
    ASSERT(destination_format != PixelFormat::none);
    ASSERT(start_read_result != StartReadResult::failure);
    auto* const renderer = Direct3D11Renderer::instance();
    auto* const device_context = renderer->device_context.Get();
    if (staging_texture == nullptr || destination == nullptr) {
        start_read_result = StartReadResult::failure;
        return false;
    }
    if (start_read_result == StartReadResult::pending && event_query != nullptr) {
        auto const status = device_context->GetData(event_query.Get(), nullptr, 0, 0);
        if (status == S_FALSE) {
            return false;
        }
        if (status != S_OK) {
            Direct3D11Result::check(renderer->device.Get(), status, "readColorPixels: cannot getdata from query");
            start_read_result = StartReadResult::failure;
            return false;
        }
    }
    D3D11_MAPPED_SUBRESOURCE mapped = {};
    auto const map_result = device_context->Map(staging_texture.Get(), 0, D3D11_MAP_READ, 0, &mapped);
    if (map_result < 0) {
        Direct3D11Result::check(renderer->device.Get(), map_result, "readColorPixels: cannot map staging buffer");
        start_read_result = StartReadResult::failure;
        return false;
    }
    auto const* const source = static_cast<std::uint8_t const*>(mapped.pData);
    auto* const target = static_cast<std::uint8_t*>(destination);
    auto const rgba_destination = destination_format == PixelFormat::rgba8 || destination_format == PixelFormat::bgra8;
    switch (staging_format) {
    case DXGI_FORMAT_R16G16B16A16_FLOAT:
        if (destination_format == PixelFormat::rgba16_float) {
            copy_pixel_rows(8, flip_vertically, width, height, source, mapped.RowPitch, target);
        } else {
            log_warning("finishReadColorPixels: unsupported dst format for rgba16f: %d\n", static_cast<int>(destination_format));
        }
        break;
    case DXGI_FORMAT_R10G10B10A2_UNORM:
        if (destination_format == PixelFormat::rgb10a2) {
            copy_pixel_rows(4, flip_vertically, width, height, source, mapped.RowPitch, target);
        } else {
            log_warning("finishReadColorPixels: unsupported dst format for rgb10a2\n");
        }
        break;
    case DXGI_FORMAT_R8G8B8A8_UNORM:
    case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
        if (rgba_destination) {
            copy_pixel_rows_swapping_red_and_blue(false, destination_format == PixelFormat::bgra8, flip_vertically, width, height, source, mapped.RowPitch,
                                                  target);
        } else {
            log_warning("finishReadColorPixels: unsupported dst format for rgba8\n");
        }
        break;
    case DXGI_FORMAT_R32_FLOAT:
        if (destination_format == PixelFormat::r32_float) {
            copy_pixel_rows(4, flip_vertically, width, height, source, mapped.RowPitch, target);
        } else {
            log_warning("finishReadColorPixels: unsupported dst format for r32f: %d\n", static_cast<int>(destination_format));
        }
        break;
    case DXGI_FORMAT_B8G8R8A8_UNORM:
    case DXGI_FORMAT_B8G8R8X8_UNORM:
    case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
    case DXGI_FORMAT_B8G8R8X8_UNORM_SRGB:
        if (rgba_destination) {
            copy_pixel_rows_swapping_red_and_blue(true, destination_format == PixelFormat::bgra8, flip_vertically, width, height, source, mapped.RowPitch,
                                                  target);
        } else {
            log_warning("finishReadColorPixels: unsupported dst format for bgra8\n");
        }
        break;
    default:
        log_warning("finishReadColorPixels: unsupported src format (%d)\n", static_cast<int>(staging_format));
        start_read_result = StartReadResult::failure;
        device_context->Unmap(staging_texture.Get(), 0);
        return false;
    }
    device_context->Unmap(staging_texture.Get(), 0);
    destination_format = PixelFormat::none;
    start_read_result = StartReadResult::failure;
    return true;
}

}
