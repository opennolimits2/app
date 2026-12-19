#include "engine/vulkan/vulkan_pipeline_key.hpp"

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

}
