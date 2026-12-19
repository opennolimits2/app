#include "engine/dx11/direct3d11_frame_buffer.hpp"

#include "engine/allege.hpp"
#include "engine/dx11/direct3d11_render_buffer.hpp"
#include "engine/dx11/direct3d11_renderer.hpp"
#include "engine/dx11/direct3d11_result.hpp"
#include "engine/dx11/direct3d11_texture.hpp"
#include "engine/log_function.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/runtime_exception.hpp"

#include <mutex>

namespace engine::dx11 {

Direct3D11FrameBuffer::Direct3D11FrameBuffer(FrameBufferUsage usage) : FrameBuffer(usage) {
}

Direct3D11FrameBuffer::~Direct3D11FrameBuffer() {
    auto* const renderer = Direct3D11Renderer::instance();
    if (renderer == nullptr) {
        return;
    }
    RendererContextLock const context_lock(renderer);
    renderer->context.unbind_frame_buffer(this);
}

void Direct3D11FrameBuffer::begin_modify() {
    reset_attachment_sizes();
    depth_bits = 0;
    stencil_bits = 0;
    views_valid = false;
    for (auto& view : render_target_views) {
        view.Reset();
    }
    depth_stencil_view.Reset();
}

void Direct3D11FrameBuffer::attach_color_render_buffer(RendererContext*, std::shared_ptr<RenderBuffer> const* render_buffer, std::int32_t index) {
    views_valid = false;
    ASSERT(index >= 0 && index < static_cast<std::int32_t>(COLOR_ATTACHMENT_COUNT));
    if (*render_buffer != nullptr && static_cast<Direct3D11RenderBuffer const&>(**render_buffer).render_target_view == nullptr) {
        log_error("RenderBuffer is not render target\n");
    }
    auto const slot = static_cast<std::size_t>(index);
    textures[slot].reset();
    render_buffers[slot] = *render_buffer;
}

void Direct3D11FrameBuffer::attach_color_texture(RendererContext*, std::shared_ptr<Texture> const* texture, std::int32_t index) {
    views_valid = false;
    ASSERT(index >= 0 && index < static_cast<std::int32_t>(COLOR_ATTACHMENT_COUNT));
    if (*texture != nullptr && !static_cast<Direct3D11Texture const&>(**texture).render_target) {
        log_error("Texture is not a render target texture\n");
    }
    auto const slot = static_cast<std::size_t>(index);
    render_buffers[slot].reset();
    textures[slot] = *texture;
}

void Direct3D11FrameBuffer::attach_depth_render_buffer(RendererContext*, std::shared_ptr<RenderBuffer> const* render_buffer) {
    views_valid = false;
    if (*render_buffer != nullptr && static_cast<Direct3D11RenderBuffer const&>(**render_buffer).depth_stencil_view == nullptr) {
        leveled_log()(LogLevel::error, "%s\n", "RenderBuffer is not depth/stencil");
    }
    textures[depth_attachment_index].reset();
    render_buffers[depth_attachment_index] = *render_buffer;
}

void Direct3D11FrameBuffer::attach_depth_texture(RendererContext*, std::shared_ptr<Texture> const* texture) {
    views_valid = false;
    if (*texture != nullptr && !static_cast<Direct3D11Texture const&>(**texture).depth_stencil) {
        log_error("Texture is not a depth/stencil texture\n");
    }
    render_buffers[depth_attachment_index].reset();
    textures[depth_attachment_index] = *texture;
}

FrameBufferStatus Direct3D11FrameBuffer::check_status(RendererContext*, bool report) {
    auto color = false;
    auto depth = false;
    reset_attachment_sizes();
    auto const add_attachment = [this](std::size_t index) {
        if (auto const& render_buffer = render_buffers[index]; render_buffer != nullptr) {
            add_attachment_size(render_buffer->size.width, render_buffer->size.height, render_buffer->msaa);
            return true;
        }
        if (auto const& texture = textures[index]; texture != nullptr) {
            add_attachment_size(texture->size.width, texture->size.height, texture->msaa);
            return true;
        }
        return false;
    };
    for (std::size_t index = 0; index < COLOR_ATTACHMENT_COUNT; ++index) {
        color = add_attachment(index) || color;
    }
    depth = add_attachment(depth_attachment_index);
    auto const status = check_attachment_sizes(report);
    if (status != FrameBufferStatus::complete || color || depth) {
        return status;
    }
    if (report) {
        leveled_log()(LogLevel::warning, "%s\n", "FrameBuffer incomplete: neither color nor depth/stencil specified");
    }
    return FrameBufferStatus::incomplete;
}

void Direct3D11FrameBuffer::end_modify(RendererContext* context) {
    auto* const renderer = Direct3D11Renderer::instance();
    auto* const device = renderer->device.Get();
    depth_bits = 0;
    stencil_bits = 0;
    for (auto& view : render_target_views) {
        view.Reset();
    }
    depth_stencil_view.Reset();
    if (check_status(context, false) != FrameBufferStatus::complete) {
        views_valid = false;
        return;
    }
    views_valid = true;
    if (auto const& render_buffer = render_buffers[depth_attachment_index]; render_buffer != nullptr) {
        auto const& buffer = static_cast<Direct3D11RenderBuffer const&>(*render_buffer);
        Direct3D11Renderer::depth_stencil_bits(buffer.description.Format, &depth_bits, &stencil_bits);
        depth_stencil_view = buffer.depth_stencil_view;
    } else if (auto const& depth_texture = textures[depth_attachment_index]; depth_texture != nullptr) {
        auto const& texture = static_cast<Direct3D11Texture const&>(*depth_texture);
        Direct3D11Renderer::depth_stencil_bits(texture.description.Format, &depth_bits, &stencil_bits);
        auto const format = texture.description.Format;
        if (format != DXGI_FORMAT_R24G8_TYPELESS && format != DXGI_FORMAT_D24_UNORM_S8_UINT && format != DXGI_FORMAT_R24_UNORM_X8_TYPELESS) {
            throw RuntimeException("InternalError: unknown  depth stencil texture format", true);
        }
        auto const multisampled = texture.msaa >= 1 && texture.msaa <= 0xfe;
        D3D11_DEPTH_STENCIL_VIEW_DESC const description = {
            .Format = DXGI_FORMAT_D24_UNORM_S8_UINT,
            .ViewDimension = multisampled ? D3D11_DSV_DIMENSION_TEXTURE2DMS : D3D11_DSV_DIMENSION_TEXTURE2D,
            .Flags = 0,
        };
        HRESULT result = S_OK;
        {
            std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
            result = device->CreateDepthStencilView(texture.texture.Get(), &description, depth_stencil_view.GetAddressOf());
        }
        Direct3D11Result::check(device, result, "Cannot create depth stencil view");
    }
    for (std::size_t index = 0; index < COLOR_ATTACHMENT_COUNT; ++index) {
        if (auto const& render_buffer = render_buffers[index]; render_buffer != nullptr) {
            render_target_views[index] = static_cast<Direct3D11RenderBuffer const&>(*render_buffer).render_target_view;
            continue;
        }
        auto const& color_texture = textures[index];
        if (color_texture == nullptr) {
            continue;
        }
        auto const& texture = static_cast<Direct3D11Texture const&>(*color_texture);
        auto const multisampled = texture.msaa >= 1 && texture.msaa <= 0xfe;
        D3D11_RENDER_TARGET_VIEW_DESC const description = {
            .Format = DXGI_FORMAT_UNKNOWN,
            .ViewDimension = multisampled ? D3D11_RTV_DIMENSION_TEXTURE2DMS : D3D11_RTV_DIMENSION_TEXTURE2D,
        };
        HRESULT result = S_OK;
        {
            std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
            result = device->CreateRenderTargetView(texture.texture.Get(), &description, render_target_views[index].ReleaseAndGetAddressOf());
        }
        Direct3D11Result::check(device, result, "Cannot create render target view");
    }
}

Direct3D11FrameBuffer* Direct3D11FrameBuffer::unused_slot_twelve() {
    clear_attachments_per_frame(Direct3D11Renderer::instance()->alternate_frame_rendering_frame);
    return this;
}

Direct3D11FrameBuffer* Direct3D11FrameBuffer::unused_slot_thirteen() {
    return this;
}

ID3D11Resource* Direct3D11FrameBuffer::attachment_resource(std::size_t index, std::int32_t frame, bool* changed) const {
    *changed = false;
    if (auto const& render_buffer = render_buffers[index]; render_buffer != nullptr) {
        auto& buffer = static_cast<Direct3D11RenderBuffer&>(*render_buffer);
        *changed = buffer.frame_identifier != frame;
        buffer.frame_identifier = frame;
        return buffer.texture.Get();
    }
    if (auto const& attached = textures[index]; attached != nullptr) {
        auto& texture = static_cast<Direct3D11Texture&>(*attached);
        *changed = texture.frame_identifier != frame;
        texture.frame_identifier = frame;
        return texture.texture.Get();
    }
    return nullptr;
}

void Direct3D11FrameBuffer::clear_attachments_per_frame(std::int32_t frame) {
    auto* const renderer = Direct3D11Renderer::instance();
    if (!renderer->alternate_frame_rendering) {
        return;
    }
    auto* const device_context = renderer->device_context.Get();
    if (!renderer->supports_discard()) {
        for (std::size_t index = 0; index < COLOR_ATTACHMENT_COUNT; ++index) {
            if (render_target_views[index] == nullptr) {
                continue;
            }
            auto changed = false;
            attachment_resource(index, frame, &changed);
            if (changed) {
                device_context->ClearRenderTargetView(render_target_views[index].Get(), renderer->clear_color_values.data());
            }
        }
        if (depth_stencil_view == nullptr) {
            return;
        }
        auto changed = false;
        attachment_resource(depth_attachment_index, frame, &changed);
        if (changed) {
            device_context->ClearDepthStencilView(depth_stencil_view.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
        }
        return;
    }
    std::array<ID3D11Resource*, attachment_count> resources = {};
    std::size_t count = 0;
    auto changed = false;
    if (auto* const depth = attachment_resource(depth_attachment_index, frame, &changed); depth != nullptr && changed) {
        resources[count] = depth;
        ++count;
    }
    for (std::size_t index = 0; index < COLOR_ATTACHMENT_COUNT; ++index) {
        if (auto* const color = attachment_resource(index, frame, &changed); color != nullptr && changed) {
            resources[count] = color;
            ++count;
        }
    }
    for (std::size_t index = 0; index < count; ++index) {
        renderer->device_context1->DiscardResource(resources[index]);
    }
}

void Direct3D11FrameBuffer::discard_attachments(bool color, bool depth_stencil) {
    auto* const renderer = Direct3D11Renderer::instance();
    if (!renderer->supports_discard()) {
        return;
    }
    auto const frame = renderer->alternate_frame_rendering_frame;
    std::array<ID3D11Resource*, attachment_count> resources = {};
    std::size_t count = 0;
    auto changed = false;
    if (color) {
        for (std::size_t index = 0; index < COLOR_ATTACHMENT_COUNT; ++index) {
            if (auto* const resource = attachment_resource(index, frame, &changed); resource != nullptr) {
                resources[count] = resource;
                ++count;
            }
        }
    }
    if (depth_stencil) {
        if (auto* const resource = attachment_resource(depth_attachment_index, frame, &changed); resource != nullptr) {
            resources[count] = resource;
            ++count;
        }
    }
    for (std::size_t index = 0; index < count; ++index) {
        renderer->device_context1->DiscardResource(resources[index]);
    }
}

}
