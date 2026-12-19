#pragma once

#include "engine/read_color_pixels_cache.hpp"
#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_buffer.hpp"

#include <cstdint>

namespace engine::vulkan {

struct VulkanReadColorPixelsCache : ReadColorPixelsCache {
    VulkanBuffer readback;
    VkFormat source_format = VK_FORMAT_UNDEFINED;
    PixelFormat destination_format = PixelFormat::none;
    std::uint32_t bytes_per_pixel = 0;
    std::uint64_t completion_value = 0;

    VulkanReadColorPixelsCache();
    ~VulkanReadColorPixelsCache() override;
    bool start_read(RendererContext* context, FrameBuffer* frame_buffer, std::uint32_t attachment, ViewportRectangle const* viewport, PixelFormat format,
                    bool asynchronous) override;
    bool is_read_complete() const override;
    bool finish_read(void const* unused, bool flip_vertically, void* destination) override;

    static std::uint32_t destination_bytes(PixelFormat format);
    static bool swaps_red_and_blue(VkFormat source, PixelFormat destination);
};

}
