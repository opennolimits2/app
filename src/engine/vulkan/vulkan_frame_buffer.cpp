#include "engine/vulkan/vulkan_frame_buffer.hpp"

#include "engine/allege.hpp"
#include "engine/log_function.hpp"
#include "engine/vulkan/vulkan_render_buffer.hpp"
#include "engine/vulkan/vulkan_renderer.hpp"
#include "engine/vulkan/vulkan_texture.hpp"

#include <algorithm>

namespace engine::vulkan {

VulkanFrameBuffer::VulkanFrameBuffer(FrameBufferUsage usage) : FrameBuffer(usage) {}

VulkanFrameBuffer::~VulkanFrameBuffer() {
    auto* const renderer = VulkanRenderer::instance();
    if (renderer == nullptr) {
        return;
    }
    unregister_render_target();
    renderer->context.release_frame_buffer(this);
}

void VulkanFrameBuffer::register_render_target() {
    unregister_render_target();
    registered_render_target = VulkanPipelineKey::for_render_target(colors, depth_stencil);
    VulkanRenderer::instance()->pipeline_cache.add_render_target(static_cast<FrameBufferUsage>(attachment_bits), *registered_render_target);
}

void VulkanFrameBuffer::unregister_render_target() {
    if (!registered_render_target.has_value()) {
        return;
    }
    VulkanRenderer::instance()->pipeline_cache.remove_render_target(static_cast<FrameBufferUsage>(attachment_bits), *registered_render_target);
    registered_render_target.reset();
}

void VulkanFrameBuffer::begin_modify() {
    unregister_render_target();
    reset_attachment_sizes();
    depth_bits = 0;
    stencil_bits = 0;
    views_valid = false;
    colors = {};
    depth_stencil = {};
}

void VulkanFrameBuffer::attach_color_render_buffer(RendererContext*, std::shared_ptr<RenderBuffer> const* render_buffer, std::int32_t index) {
    views_valid = false;
    ASSERT(index >= 0 && index < static_cast<std::int32_t>(COLOR_ATTACHMENT_COUNT));
    if (*render_buffer != nullptr && static_cast<VulkanRenderBuffer const&>(**render_buffer).format_entry.depth_stencil()) {
        log_error("RenderBuffer is not render target\n");
    }
    auto const slot = static_cast<std::size_t>(index);
    textures[slot].reset();
    render_buffers[slot] = *render_buffer;
}

void VulkanFrameBuffer::attach_color_texture(RendererContext*, std::shared_ptr<Texture> const* texture, std::int32_t index) {
    views_valid = false;
    ASSERT(index >= 0 && index < static_cast<std::int32_t>(COLOR_ATTACHMENT_COUNT));
    if (*texture != nullptr && !static_cast<VulkanTexture const&>(**texture).render_target) {
        log_error("Texture is not a render target texture\n");
    }
    auto const slot = static_cast<std::size_t>(index);
    render_buffers[slot].reset();
    textures[slot] = *texture;
}

void VulkanFrameBuffer::attach_depth_render_buffer(RendererContext*, std::shared_ptr<RenderBuffer> const* render_buffer) {
    views_valid = false;
    if (*render_buffer != nullptr && !static_cast<VulkanRenderBuffer const&>(**render_buffer).format_entry.depth_stencil()) {
        log_error("RenderBuffer is not depth/stencil\n");
    }
    textures[depth_attachment_index].reset();
    render_buffers[depth_attachment_index] = *render_buffer;
}

void VulkanFrameBuffer::attach_depth_texture(RendererContext*, std::shared_ptr<Texture> const* texture) {
    views_valid = false;
    if (*texture != nullptr && !static_cast<VulkanTexture const&>(**texture).depth_stencil) {
        log_error("Texture is not a depth/stencil texture\n");
    }
    render_buffers[depth_attachment_index].reset();
    textures[depth_attachment_index] = *texture;
}

FrameBufferStatus VulkanFrameBuffer::check_status(RendererContext*, bool report) {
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
        log_warning("FrameBuffer incomplete: neither color nor depth/stencil specified\n");
    }
    return FrameBufferStatus::incomplete;
}

void VulkanFrameBuffer::end_modify(RendererContext* context) {
    depth_bits = 0;
    stencil_bits = 0;
    colors = {};
    depth_stencil = {};
    if (check_status(context, false) != FrameBufferStatus::complete) {
        views_valid = false;
        return;
    }
    views_valid = true;
    if (auto const& render_buffer = render_buffers[depth_attachment_index]; render_buffer != nullptr) {
        auto& buffer = static_cast<VulkanRenderBuffer&>(*render_buffer);
        depth_bits = buffer.format_entry.depth_bits;
        stencil_bits = buffer.format_entry.stencil_bits;
        depth_stencil = buffer.attachment();
    } else if (auto const& depth_texture = textures[depth_attachment_index]; depth_texture != nullptr) {
        auto& texture = static_cast<VulkanTexture&>(*depth_texture);
        depth_bits = texture.format_entry.depth_bits;
        stencil_bits = texture.format_entry.stencil_bits;
        depth_stencil = texture.attachment();
    }
    for (std::size_t index = 0; index < COLOR_ATTACHMENT_COUNT; ++index) {
        if (auto const& render_buffer = render_buffers[index]; render_buffer != nullptr) {
            colors[index] = static_cast<VulkanRenderBuffer&>(*render_buffer).attachment();
        } else if (auto const& color_texture = textures[index]; color_texture != nullptr) {
            colors[index] = static_cast<VulkanTexture&>(*color_texture).attachment();
        }
    }
    register_render_target();
}

VulkanFrameBuffer* VulkanFrameBuffer::unused_slot_twelve() {
    return this;
}

VulkanFrameBuffer* VulkanFrameBuffer::unused_slot_thirteen() {
    return this;
}

}
