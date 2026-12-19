#pragma once

#include "engine/matrix_state.hpp"
#include "engine/native_draw_program.hpp"
#include "engine/render_program.hpp"
#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_sampler_parameters.hpp"
#include "engine/vulkan/vulkan_shader.hpp"
#include "engine/vulkan/vulkan_texture_kind.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine::vulkan {

struct VulkanRenderProgram : NativeDrawProgram {
    static constexpr std::size_t VERTEX_STAGE = 0;
    static constexpr std::size_t FRAGMENT_STAGE = 1;

    struct SamplerOverride {
        std::uint32_t unit = 0;
        VulkanSamplerParameters parameters;

        bool operator==(SamplerOverride const&) const = default;
    };

    struct Stage {
        std::int32_t vector_count = 0;
        bool environment_range = false;
        UniformArrayGroup pass_uniforms;
        UniformArrayGroup object_uniforms;

        bool operator==(Stage const&) const = default;
    };

    std::shared_ptr<VulkanShader> vertex_shader;
    std::shared_ptr<VulkanShader> fragment_shader;
    std::uint32_t input_layout = 0;
    VkCompareOp depth_compare = VK_COMPARE_OP_LESS_OR_EQUAL;
    bool blend_enabled = false;
    VkBlendFactor source_blend = VK_BLEND_FACTOR_ONE;
    VkBlendFactor destination_blend = VK_BLEND_FACTOR_ZERO;
    bool alpha_to_coverage = false;
    std::uint32_t color_attachment_count = 0;
    std::uint32_t color_write_masks = UINT32_MAX;
    std::array<VulkanTextureKind, VulkanShader::TEXTURE_UNIT_COUNT> texture_kinds = {};
    std::vector<SamplerOverride> samplers;
    MatrixStateBit state_matrix_request{};
    std::vector<StateUniformParameter> state_parameters;
    MatrixStateBit object_matrix_request{};
    std::array<Stage, 2> stages;

    bool equals(NativeDrawProgram const& other) const override;
    VulkanSamplerParameters const* sampler_override(std::uint32_t unit) const;
};

}
