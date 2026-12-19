#pragma once

#include "engine/vulkan/vulkan.hpp"

#include <cstdint>
#include <vector>

namespace engine {
struct VertexBufferBindSetup;
struct VertexFormat;
}

namespace engine::vulkan {

struct VulkanInputLayout {
    static constexpr std::uint32_t VERTEX_BINDING = 0;
    static constexpr std::uint32_t INSTANCE_BINDING = 1;
    static constexpr std::uint32_t INSTANCE_STRIDE = 0x60;
    static constexpr std::uint32_t INSTANCE_COLUMN_BYTES = 0x10;

    static VulkanInputLayout for_bind_setup(VertexBufferBindSetup const& bind_setup, VertexFormat const& format);

    void add_attribute(std::uint32_t location, std::uint32_t binding, VkFormat format, std::uint32_t offset);
    bool operator==(VulkanInputLayout const& other) const;

    std::vector<VkVertexInputAttributeDescription> attributes;
    std::uint32_t attribute_mask = 0;
    bool instanced = false;
};

}
