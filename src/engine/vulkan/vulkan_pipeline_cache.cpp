#include "engine/vulkan/vulkan_pipeline_cache.hpp"

#include "engine/log_function.hpp"
#include "engine/renderer.hpp"
#include "engine/vulkan/vulkan_result.hpp"
#include "engine/vulkan/vulkan_uniform_state.hpp"

#include <array>
#include <vector>

namespace engine::vulkan {

bool VulkanPipelineCache::initialize(VkDevice owning_device, bool negative_one_to_one_depth) {
    device = owning_device;
    depth_clip_control = negative_one_to_one_depth;
    std::array<VkDescriptorSetLayoutBinding, UNIFORM_BINDING_COUNT> uniform_bindings = {};
    for (std::uint32_t binding = 0; binding < UNIFORM_BINDING_COUNT; ++binding) {
        uniform_bindings[binding] = {
            .binding = binding,
            .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
        };
    }
    VkDescriptorSetLayoutCreateInfo const uniform_description = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = UNIFORM_BINDING_COUNT,
        .pBindings = uniform_bindings.data(),
    };
    VkDescriptorSetLayout created_uniform_layout = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreateDescriptorSetLayout(device, &uniform_description, nullptr, &created_uniform_layout), "vkCreateDescriptorSetLayout")) {
        return false;
    }
    uniform_layout = VulkanDeviceObject<VkDescriptorSetLayout>(device, created_uniform_layout, vkDestroyDescriptorSetLayout);
    std::array<VkDescriptorSetLayoutBinding, TEXTURE_UNIT_COUNT> texture_bindings = {};
    for (std::uint32_t unit = 0; unit < TEXTURE_UNIT_COUNT; ++unit) {
        texture_bindings[unit] = {
            .binding = unit,
            .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
        };
    }
    VkDescriptorSetLayoutCreateInfo const texture_description = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR,
        .bindingCount = TEXTURE_UNIT_COUNT,
        .pBindings = texture_bindings.data(),
    };
    VkDescriptorSetLayout created_texture_layout = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreateDescriptorSetLayout(device, &texture_description, nullptr, &created_texture_layout), "vkCreateDescriptorSetLayout")) {
        return false;
    }
    texture_layout = VulkanDeviceObject<VkDescriptorSetLayout>(device, created_texture_layout, vkDestroyDescriptorSetLayout);
    std::array const set_layouts = {uniform_layout.get(), texture_layout.get()};
    VkPushConstantRange const environment_bases = {
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
        .offset = 0,
        .size = sizeof(VulkanUniformState::NOT_INSTANCED_BASES),
    };
    VkPipelineLayoutCreateInfo const layout_description = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = static_cast<std::uint32_t>(set_layouts.size()),
        .pSetLayouts = set_layouts.data(),
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &environment_bases,
    };
    VkPipelineLayout created_pipeline_layout = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreatePipelineLayout(device, &layout_description, nullptr, &created_pipeline_layout), "vkCreatePipelineLayout")) {
        return false;
    }
    pipeline_layout = VulkanDeviceObject<VkPipelineLayout>(device, created_pipeline_layout, vkDestroyPipelineLayout);
    VkPipelineCacheCreateInfo const cache_description = {.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
    VkPipelineCache created_cache = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreatePipelineCache(device, &cache_description, nullptr, &created_cache), "vkCreatePipelineCache")) {
        return false;
    }
    cache = VulkanDeviceObject<VkPipelineCache>(device, created_cache, vkDestroyPipelineCache);
    return true;
}

void VulkanPipelineCache::shutdown() {
    pipelines.clear();
    cache.reset();
    pipeline_layout.reset();
    texture_layout.reset();
    uniform_layout.reset();
    device = VK_NULL_HANDLE;
}

VkPipelineLayout VulkanPipelineCache::layout() const {
    return pipeline_layout.get();
}

VkDescriptorSetLayout VulkanPipelineCache::uniform_set_layout() const {
    return uniform_layout.get();
}

std::size_t VulkanPipelineCache::pipeline_count() const {
    return pipelines.size();
}

VkPrimitiveTopology VulkanPipelineCache::base_topology(VulkanTopologyClass topology_class) {
    switch (topology_class) {
    case VulkanTopologyClass::lines:
        return VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
    case VulkanTopologyClass::points:
        return VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
    default:
        return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    }
}

VkPipeline VulkanPipelineCache::obtain(VulkanPipelineKey const& key, VkShaderModule vertex_module, VkShaderModule fragment_module,
                                       VulkanInputLayout const& input_layout, std::uint32_t shader_attributes) {
    if (auto const found = pipelines.find(key); found != pipelines.end()) {
        return found->second.get();
    }
    auto const pipeline = create(key, vertex_module, fragment_module, input_layout, shader_attributes);
    pipelines.emplace(key, VulkanDeviceObject<VkPipeline>(device, pipeline, vkDestroyPipeline));
    return pipeline;
}

VkPipeline VulkanPipelineCache::create(VulkanPipelineKey const& key, VkShaderModule vertex_module, VkShaderModule fragment_module,
                                       VulkanInputLayout const& input_layout, std::uint32_t shader_attributes) {
    std::array const stages = {
        VkPipelineShaderStageCreateInfo{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_VERTEX_BIT,
            .module = vertex_module,
            .pName = "main",
        },
        VkPipelineShaderStageCreateInfo{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
            .module = fragment_module,
            .pName = "main",
        },
    };
    std::vector<VkVertexInputBindingDescription> bindings = {
        {.binding = VulkanInputLayout::VERTEX_BINDING, .stride = 0, .inputRate = VK_VERTEX_INPUT_RATE_VERTEX},
    };
    if (input_layout.instanced) {
        bindings.push_back({.binding = VulkanInputLayout::INSTANCE_BINDING, .stride = VulkanInputLayout::INSTANCE_STRIDE, .inputRate = VK_VERTEX_INPUT_RATE_INSTANCE});
    }
    auto attributes = input_layout.attributes;
    for (std::uint32_t location = 0; location < Renderer::MAX_VERTEX_ATTRIB_ARRAYS; ++location) {
        if ((shader_attributes & (1u << location)) != 0 && (input_layout.attribute_mask & (1u << location)) == 0) {
            attributes.push_back({.location = location, .binding = VulkanInputLayout::VERTEX_BINDING, .format = VK_FORMAT_R8G8B8A8_UNORM, .offset = 0});
        }
    }
    VkPipelineVertexInputStateCreateInfo const vertex_input = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = static_cast<std::uint32_t>(bindings.size()),
        .pVertexBindingDescriptions = bindings.data(),
        .vertexAttributeDescriptionCount = static_cast<std::uint32_t>(attributes.size()),
        .pVertexAttributeDescriptions = attributes.data(),
    };
    VkPipelineInputAssemblyStateCreateInfo const input_assembly = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = base_topology(key.topology_class),
    };
    VkPipelineViewportDepthClipControlCreateInfoEXT const depth_clip = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_DEPTH_CLIP_CONTROL_CREATE_INFO_EXT,
        .negativeOneToOne = VK_TRUE,
    };
    VkPipelineViewportStateCreateInfo const viewport = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .pNext = depth_clip_control ? &depth_clip : nullptr,
        .viewportCount = 1,
        .scissorCount = 1,
    };
    VkPipelineRasterizationStateCreateInfo const rasterization = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = VK_CULL_MODE_BACK_BIT,
        .frontFace = VK_FRONT_FACE_CLOCKWISE,
        .lineWidth = 1.0f,
    };
    VkPipelineMultisampleStateCreateInfo const multisample = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = key.samples,
        .alphaToCoverageEnable = key.alpha_to_coverage ? VK_TRUE : VK_FALSE,
    };
    VkStencilOpState const stencil = {
        .failOp = VK_STENCIL_OP_KEEP,
        .passOp = VK_STENCIL_OP_KEEP,
        .depthFailOp = VK_STENCIL_OP_KEEP,
        .compareOp = VK_COMPARE_OP_ALWAYS,
        .compareMask = 0xff,
        .writeMask = 0xff,
    };
    VkPipelineDepthStencilStateCreateInfo const depth_stencil = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = VK_TRUE,
        .depthWriteEnable = VK_TRUE,
        .depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL,
        .front = stencil,
        .back = stencil,
        .maxDepthBounds = 1.0f,
    };
    std::array<VkPipelineColorBlendAttachmentState, VulkanPipelineKey::MAXIMUM_COLOR_ATTACHMENTS> blend_attachments = {};
    for (std::uint32_t attachment = 0; attachment < key.color_attachment_count; ++attachment) {
        blend_attachments[attachment] = {
            .blendEnable = key.blend_enabled ? VK_TRUE : VK_FALSE,
            .srcColorBlendFactor = key.source_blend,
            .dstColorBlendFactor = key.destination_blend,
            .colorBlendOp = VK_BLEND_OP_ADD,
            .srcAlphaBlendFactor = key.source_blend,
            .dstAlphaBlendFactor = key.destination_blend,
            .alphaBlendOp = VK_BLEND_OP_ADD,
            .colorWriteMask = (key.color_write_masks >> (attachment * 4)) & 0xf,
        };
    }
    VkPipelineColorBlendStateCreateInfo const color_blend = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = key.color_attachment_count,
        .pAttachments = blend_attachments.data(),
    };
    std::array const dynamic_states = {
        VK_DYNAMIC_STATE_VIEWPORT,
        VK_DYNAMIC_STATE_SCISSOR,
        VK_DYNAMIC_STATE_CULL_MODE,
        VK_DYNAMIC_STATE_FRONT_FACE,
        VK_DYNAMIC_STATE_PRIMITIVE_TOPOLOGY,
        VK_DYNAMIC_STATE_DEPTH_TEST_ENABLE,
        VK_DYNAMIC_STATE_DEPTH_WRITE_ENABLE,
        VK_DYNAMIC_STATE_DEPTH_COMPARE_OP,
        VK_DYNAMIC_STATE_STENCIL_TEST_ENABLE,
        VK_DYNAMIC_STATE_STENCIL_OP,
        VK_DYNAMIC_STATE_STENCIL_COMPARE_MASK,
        VK_DYNAMIC_STATE_STENCIL_WRITE_MASK,
        VK_DYNAMIC_STATE_STENCIL_REFERENCE,
        VK_DYNAMIC_STATE_DEPTH_BIAS,
        VK_DYNAMIC_STATE_DEPTH_BIAS_ENABLE,
        VK_DYNAMIC_STATE_VERTEX_INPUT_BINDING_STRIDE,
    };
    VkPipelineDynamicStateCreateInfo const dynamic_state = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = static_cast<std::uint32_t>(dynamic_states.size()),
        .pDynamicStates = dynamic_states.data(),
    };
    VkPipelineRenderingCreateInfo const rendering = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .colorAttachmentCount = key.color_attachment_count,
        .pColorAttachmentFormats = key.color_formats.data(),
        .depthAttachmentFormat = key.depth_format,
        .stencilAttachmentFormat = key.stencil_format,
    };
    VkGraphicsPipelineCreateInfo const description = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = &rendering,
        .stageCount = static_cast<std::uint32_t>(stages.size()),
        .pStages = stages.data(),
        .pVertexInputState = &vertex_input,
        .pInputAssemblyState = &input_assembly,
        .pViewportState = &viewport,
        .pRasterizationState = &rasterization,
        .pMultisampleState = &multisample,
        .pDepthStencilState = &depth_stencil,
        .pColorBlendState = &color_blend,
        .pDynamicState = &dynamic_state,
        .layout = pipeline_layout.get(),
    };
    VkPipeline pipeline = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreateGraphicsPipelines(device, cache.get(), 1, &description, nullptr, &pipeline), "vkCreateGraphicsPipelines")) {
        log_error("Vulkan: pipeline for shaders %u/%u, layout %u, %u color targets not created\n", key.vertex_shader, key.fragment_shader, key.input_layout,
                  static_cast<unsigned>(key.color_attachment_count));
        return VK_NULL_HANDLE;
    }
    return pipeline;
}

}
