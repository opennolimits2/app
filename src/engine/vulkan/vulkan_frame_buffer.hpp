#pragma once

#include "engine/frame_buffer.hpp"
#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_attachment.hpp"
#include "engine/vulkan/vulkan_pipeline_key.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

namespace engine::vulkan {

struct VulkanFrameBuffer : FrameBuffer {
    static constexpr std::size_t COLOR_ATTACHMENT_COUNT = 5;

    explicit VulkanFrameBuffer(FrameBufferUsage usage);
    ~VulkanFrameBuffer() override;
    void begin_modify() override;
    void attach_color_texture(RendererContext* context, std::shared_ptr<Texture> const* texture, std::int32_t index) override;
    void attach_color_render_buffer(RendererContext* context, std::shared_ptr<RenderBuffer> const* render_buffer, std::int32_t index) override;
    void attach_depth_texture(RendererContext* context, std::shared_ptr<Texture> const* texture) override;
    void attach_depth_render_buffer(RendererContext* context, std::shared_ptr<RenderBuffer> const* render_buffer) override;
    FrameBufferStatus check_status(RendererContext* context, bool report) override;
    void end_modify(RendererContext* context) override;
    VulkanFrameBuffer* unused_slot_twelve() override;
    VulkanFrameBuffer* unused_slot_thirteen() override;

    std::int32_t depth_bits = 0;
    std::int32_t stencil_bits = 0;
    bool views_valid = false;
    std::array<VulkanAttachment, COLOR_ATTACHMENT_COUNT> colors = {};
    VulkanAttachment depth_stencil;

private:
    void register_render_target();
    void unregister_render_target();

    std::optional<VulkanPipelineKey> registered_render_target;
};

}
