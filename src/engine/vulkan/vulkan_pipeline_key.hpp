#pragma once

#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_topology_class.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace engine::vulkan {

struct VulkanAttachment;
struct VulkanRenderProgram;

struct VulkanPipelineKey {
    static constexpr std::size_t MAXIMUM_COLOR_ATTACHMENTS = 5;

    struct Hash {
        std::size_t operator()(VulkanPipelineKey const& key) const;
    };

    std::uint32_t vertex_shader = 0;
    std::uint32_t fragment_shader = 0;
    std::uint32_t input_layout = 0;
    std::uint32_t color_write_masks = 0;
    std::array<VkFormat, MAXIMUM_COLOR_ATTACHMENTS> color_formats = {};
    VkFormat depth_format = VK_FORMAT_UNDEFINED;
    VkFormat stencil_format = VK_FORMAT_UNDEFINED;
    VkBlendFactor source_blend = VK_BLEND_FACTOR_ONE;
    VkBlendFactor destination_blend = VK_BLEND_FACTOR_ZERO;
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
    std::uint8_t color_attachment_count = 0;
    VulkanTopologyClass topology_class = VulkanTopologyClass::triangles;
    bool blend_enabled = false;
    bool alpha_to_coverage = false;

    static VulkanPipelineKey for_render_target(std::span<VulkanAttachment const> colors, VulkanAttachment const& depth_stencil);

    VulkanPipelineKey with_program(VulkanRenderProgram const& program) const;
    bool operator==(VulkanPipelineKey const&) const = default;
};

}
