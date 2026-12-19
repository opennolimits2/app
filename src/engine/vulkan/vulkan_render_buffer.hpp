#pragma once

#include "engine/render_buffer.hpp"
#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_attachment.hpp"
#include "engine/vulkan/vulkan_device_object.hpp"
#include "engine/vulkan/vulkan_format_table.hpp"
#include "engine/vulkan/vulkan_image.hpp"

#include <cstdint>
#include <memory>

namespace engine {
namespace gui {
struct Size;
}
}

namespace engine::vulkan {

struct VulkanRenderer;

struct VulkanRenderBuffer : RenderBuffer {
    static std::shared_ptr<VulkanRenderBuffer> create(VulkanRenderer& renderer, PixelFormat format, bool srgb, gui::Size const* size, std::uint8_t msaa);

    VulkanRenderBuffer(PixelFormat buffer_format, BitmapSize const* buffer_size, std::uint8_t buffer_msaa, VulkanFormatEntry const& entry);
    ~VulkanRenderBuffer() override;

    VulkanAttachment attachment();

    VulkanFormatEntry format_entry;
    VulkanImage image;
    VulkanDeviceObject<VkImageView> view;
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
};

}
