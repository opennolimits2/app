#include "engine/vulkan/vulkan_pipeline_key.hpp"

#include "engine/vulkan/vulkan_attachment.hpp"
#include "engine/vulkan/vulkan_render_program.hpp"

#include <algorithm>
#include <initializer_list>

namespace engine::vulkan {

std::size_t VulkanPipelineKey::Hash::operator()(VulkanPipelineKey const& key) const {
    std::uint64_t hash = 0xcbf29ce484222325;
    auto const mix = [&hash](std::uint64_t value) {
        hash ^= value;
        hash *= 0x100000001b3;
    };
    for (auto const value : {key.vertex_shader, key.fragment_shader, key.input_layout, key.color_write_masks}) {
        mix(value);
    }
    for (auto const format : key.color_formats) {
        mix(static_cast<std::uint64_t>(format));
    }
    mix(static_cast<std::uint64_t>(key.depth_format));
    mix(static_cast<std::uint64_t>(key.stencil_format));
    mix(static_cast<std::uint64_t>(key.source_blend));
    mix(static_cast<std::uint64_t>(key.destination_blend));
    mix(static_cast<std::uint64_t>(key.samples));
    mix(key.color_attachment_count);
    mix(static_cast<std::uint64_t>(key.topology_class));
    mix(key.blend_enabled ? 1u : 0u);
    mix(key.alpha_to_coverage ? 1u : 0u);
    return static_cast<std::size_t>(hash);
}

VulkanPipelineKey VulkanPipelineKey::for_render_target(std::span<VulkanAttachment const> colors, VulkanAttachment const& depth_stencil) {
    VulkanPipelineKey key;
    auto const attachment_count = std::min(colors.size(), MAXIMUM_COLOR_ATTACHMENTS);
    for (std::size_t index = 0; index < attachment_count; ++index) {
        auto const& attachment = colors[index];
        if (!attachment.valid()) {
            continue;
        }
        key.color_formats[index] = attachment.format;
        key.samples = attachment.samples;
        key.color_attachment_count = static_cast<std::uint8_t>(index + 1);
    }
    if (depth_stencil.valid()) {
        key.depth_format = depth_stencil.format;
        key.samples = depth_stencil.samples;
        if ((depth_stencil.aspects & VK_IMAGE_ASPECT_STENCIL_BIT) != 0) {
            key.stencil_format = depth_stencil.format;
        }
    }
    return key;
}

VulkanPipelineKey VulkanPipelineKey::with_program(VulkanRenderProgram const& program) const {
    auto key = *this;
    key.vertex_shader = program.vertex_shader->proxy->identifier;
    key.fragment_shader = program.fragment_shader->proxy->identifier;
    key.input_layout = program.input_layout;
    key.source_blend = program.blend_enabled ? program.source_blend : VK_BLEND_FACTOR_ONE;
    key.destination_blend = program.blend_enabled ? program.destination_blend : VK_BLEND_FACTOR_ZERO;
    key.blend_enabled = program.blend_enabled;
    key.alpha_to_coverage = program.alpha_to_coverage;
    key.color_write_masks = 0;
    for (std::uint32_t index = 0; index < color_attachment_count; ++index) {
        auto const mask = index < program.color_attachment_count ? (program.color_write_masks >> (index * 4)) & 0xf : 0xfu;
        key.color_write_masks |= mask << (index * 4);
    }
    return key;
}

}
