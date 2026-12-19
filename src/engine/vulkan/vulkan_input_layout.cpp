#include "engine/vulkan/vulkan_input_layout.hpp"

#include "engine/allege.hpp"
#include "engine/renderer.hpp"
#include "engine/vertex_buffer_bind_setup.hpp"
#include "engine/vertex_format.hpp"

namespace engine::vulkan {

VulkanInputLayout VulkanInputLayout::for_bind_setup(VertexBufferBindSetup const& bind_setup, VertexFormat const& format) {
    VulkanInputLayout layout;
    for (std::size_t index = 0; index < bind_setup.binding_count; ++index) {
        auto const& binding = bind_setup.bindings[index];
        auto const attribute = std::uint32_t{binding.attribute};
        if (attribute >= Renderer::MAX_VERTEX_ATTRIB_ARRAYS) {
            Tools::intern_error("Unsupported vertex buffer binding");
        }
        auto element_format = VK_FORMAT_UNDEFINED;
        switch (format.array_formats[binding.array]) {
        case VertexArrayFormat::one_float:
            element_format = VK_FORMAT_R32_SFLOAT;
            break;
        case VertexArrayFormat::two_floats:
            element_format = VK_FORMAT_R32G32_SFLOAT;
            break;
        case VertexArrayFormat::three_floats:
            element_format = VK_FORMAT_R32G32B32_SFLOAT;
            break;
        case VertexArrayFormat::four_floats:
            element_format = VK_FORMAT_R32G32B32A32_SFLOAT;
            break;
        case VertexArrayFormat::four_normalized_bytes:
            element_format = VK_FORMAT_R8G8B8A8_UNORM;
            break;
        default:
            continue;
        }
        layout.add_attribute(attribute, VERTEX_BINDING, element_format, format.array_offset(binding.array));
    }
    for (std::size_t column = 0; column < bind_setup.instance_attributes.size(); ++column) {
        auto const attribute = std::uint32_t{bind_setup.instance_attributes[column]};
        if (attribute == UINT8_MAX) {
            continue;
        }
        ASSERT(attribute < Renderer::MAX_VERTEX_ATTRIB_ARRAYS);
        layout.add_attribute(attribute, INSTANCE_BINDING, VK_FORMAT_R32G32B32A32_SFLOAT, static_cast<std::uint32_t>(column) * INSTANCE_COLUMN_BYTES);
        layout.instanced = true;
    }
    return layout;
}

void VulkanInputLayout::add_attribute(std::uint32_t location, std::uint32_t binding, VkFormat format, std::uint32_t offset) {
    attributes.push_back({.location = location, .binding = binding, .format = format, .offset = offset});
    attribute_mask |= 1u << location;
}

bool VulkanInputLayout::operator==(VulkanInputLayout const& other) const {
    if (instanced != other.instanced || attribute_mask != other.attribute_mask || attributes.size() != other.attributes.size()) {
        return false;
    }
    for (std::size_t index = 0; index < attributes.size(); ++index) {
        auto const& first = attributes[index];
        auto const& second = other.attributes[index];
        if (first.location != second.location || first.binding != second.binding || first.format != second.format || first.offset != second.offset) {
            return false;
        }
    }
    return true;
}

}
