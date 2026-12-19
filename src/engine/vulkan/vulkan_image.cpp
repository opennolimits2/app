#include "engine/vulkan/vulkan_image.hpp"

#include "engine/vulkan/vulkan_memory_allocator.hpp"
#include "engine/vulkan/vulkan_result.hpp"

#include <utility>

namespace engine::vulkan {

std::optional<VulkanImage> VulkanImage::create(VmaAllocator allocator, VkImageCreateInfo const& description, bool lazily_allocated) {
    VmaAllocationCreateInfo const allocation_description = {
        .usage = lazily_allocated ? VMA_MEMORY_USAGE_GPU_LAZILY_ALLOCATED : VMA_MEMORY_USAGE_AUTO,
    };
    VulkanImage created;
    if (!VulkanResult::succeeded(vmaCreateImage(allocator, &description, &allocation_description, &created.image, &created.allocation, nullptr),
                                 "vmaCreateImage")) {
        return std::nullopt;
    }
    created.allocator = allocator;
    created.format = description.format;
    created.extent = description.extent;
    created.level_count = description.mipLevels;
    created.layer_count = description.arrayLayers;
    created.samples = description.samples;
    created.layout = description.initialLayout;
    return created;
}

VulkanImage::VulkanImage(VulkanImage&& other) noexcept
    : format(other.format), extent(other.extent), level_count(other.level_count), layer_count(other.layer_count), samples(other.samples),
      layout(other.layout), last_transition_commands(other.last_transition_commands),
      allocator(std::exchange(other.allocator, {})), image(std::exchange(other.image, {})),
      allocation(std::exchange(other.allocation, {})) {}

VulkanImage& VulkanImage::operator=(VulkanImage&& other) noexcept {
    if (this != &other) {
        reset();
        format = other.format;
        extent = other.extent;
        level_count = other.level_count;
        layer_count = other.layer_count;
        samples = other.samples;
        layout = other.layout;
        last_transition_commands = other.last_transition_commands;
        allocator = std::exchange(other.allocator, {});
        image = std::exchange(other.image, {});
        allocation = std::exchange(other.allocation, {});
    }
    return *this;
}

VulkanImage::~VulkanImage() {
    reset();
}

void VulkanImage::reset() {
    if (image != VK_NULL_HANDLE && VulkanMemoryAllocator::alive(allocator)) {
        vmaDestroyImage(allocator, image, allocation);
    }
    allocator = VK_NULL_HANDLE;
    image = VK_NULL_HANDLE;
    allocation = VK_NULL_HANDLE;
    layout = VK_IMAGE_LAYOUT_UNDEFINED;
    last_transition_commands = VK_NULL_HANDLE;
}

VkImage VulkanImage::get() const {
    return image;
}

void VulkanImage::transition(VkCommandBuffer commands, VkImageLayout target, VkImageAspectFlags aspects) {
    if (layout == target) {
        return;
    }
    VkImageMemoryBarrier2 const barrier = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = stage_flags(layout),
        .srcAccessMask = access_flags(layout),
        .dstStageMask = stage_flags(target),
        .dstAccessMask = access_flags(target),
        .oldLayout = layout,
        .newLayout = target,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = image,
        .subresourceRange = {.aspectMask = aspects, .levelCount = VK_REMAINING_MIP_LEVELS, .layerCount = VK_REMAINING_ARRAY_LAYERS},
    };
    VkDependencyInfo const dependency = {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &barrier,
    };
    vkCmdPipelineBarrier2(commands, &dependency);
    layout = target;
    last_transition_commands = commands;
}

void VulkanImage::copy_from_buffer(VkCommandBuffer commands, VkBuffer source, VkImageAspectFlags aspects, std::span<VkBufferImageCopy const> regions) {
    transition(commands, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, aspects);
    vkCmdCopyBufferToImage(commands, source, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, static_cast<std::uint32_t>(regions.size()), regions.data());
}

VkPipelineStageFlags2 VulkanImage::stage_flags(VkImageLayout layout) {
    switch (layout) {
    case VK_IMAGE_LAYOUT_UNDEFINED:
        return VK_PIPELINE_STAGE_2_NONE;
    case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
    case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
        return VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
    case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
        return VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    case VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL:
    case VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL:
        return VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
    case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
    case VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL:
        return VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    case VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:
        return VK_PIPELINE_STAGE_2_NONE;
    default:
        return VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    }
}

VkAccessFlags2 VulkanImage::access_flags(VkImageLayout layout) {
    switch (layout) {
    case VK_IMAGE_LAYOUT_UNDEFINED:
    case VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:
        return VK_ACCESS_2_NONE;
    case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
        return VK_ACCESS_2_TRANSFER_READ_BIT;
    case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
        return VK_ACCESS_2_TRANSFER_WRITE_BIT;
    case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
        return VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    case VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL:
    case VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL:
        return VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
    case VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL:
        return VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
    default:
        return VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
    }
}

}
