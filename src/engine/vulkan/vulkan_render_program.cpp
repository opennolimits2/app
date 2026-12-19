#include "engine/vulkan/vulkan_render_program.hpp"

namespace engine::vulkan {

bool VulkanRenderProgram::equals(NativeDrawProgram const& other) const {
    auto const* const program = dynamic_cast<VulkanRenderProgram const*>(&other);
    if (program == nullptr) {
        return false;
    }
    return vertex_shader == program->vertex_shader && fragment_shader == program->fragment_shader && input_layout == program->input_layout &&
           depth_compare == program->depth_compare && blend_enabled == program->blend_enabled && source_blend == program->source_blend &&
           destination_blend == program->destination_blend && alpha_to_coverage == program->alpha_to_coverage &&
           color_attachment_count == program->color_attachment_count && color_write_masks == program->color_write_masks &&
           texture_kinds == program->texture_kinds && samplers == program->samplers && state_matrix_request == program->state_matrix_request &&
           state_parameters == program->state_parameters && object_matrix_request == program->object_matrix_request && stages == program->stages;
}

VulkanSamplerParameters const* VulkanRenderProgram::sampler_override(std::uint32_t unit) const {
    for (auto const& sampler : samplers) {
        if (sampler.unit == unit) {
            return &sampler.parameters;
        }
    }
    return nullptr;
}

}
