#pragma once

#include "engine/color_channel_mask.hpp"
#include "engine/environment_parameters.hpp"
#include "engine/environment_state.hpp"
#include "engine/file_path.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/pass_light_type.hpp"
#include "engine/render_target_attachment_bit.hpp"
#include "engine/shader_defines.hpp"
#include "engine/texture_binding.hpp"
#include "engine/universal_render_program.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct RenderPass {
    FilePath vertex_path;
    std::string vertex_text;
    ShaderDefines vertex_defines;
    FilePath fragment_path;
    std::string fragment_text;
    ShaderDefines fragment_defines;
    std::vector<QueueParameter> vertex_queue_parameters;
    std::vector<QueueParameter> fragment_queue_parameters;
    std::vector<EnvironmentState> fragment_environment_states;
    std::vector<TextureBinding> texture_bindings;
    std::vector<EnvironmentState> vertex_environment_states;
    std::vector<SamplerBinding> sampler_bindings;
    std::vector<UniformBlockBinding> uniform_block_bindings;
    IntrusivePointer<HighLevelShaderDescription> high_level_description;
    std::array<float, 7> light_parameters{};
    RenderTargetAttachmentBit pass_flags{};
    RenderTargetAttachmentBit state_flags{};
    ShaderFlag flags{};
    std::array<std::int32_t, 16> vertex_attribute_arrays{-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
    std::array<std::int8_t, 6> instance_attribute_arrays{-1, -1, -1, -1, -1, -1};
    BlendFactor source_blend = BlendFactor::zero;
    BlendFactor destination_blend = BlendFactor::zero;
    CompareFunction depth_compare = CompareFunction::less_equal;
    StencilOperation stencil_fail = StencilOperation::keep;
    StencilOperation stencil_depth_fail = StencilOperation::keep;
    StencilOperation stencil_depth_pass = StencilOperation::keep;
    CompareFunction stencil_compare = CompareFunction::always;
    std::uint8_t stencil_mask = 0xff;
    std::uint8_t stencil_reference = 0;
    PassLightType light_type = PassLightType::none;
    bool alpha_to_coverage = false;
    bool stencil = false;
    bool blend = false;
    bool polygon_offset = false;
    bool disable_depth_writes = false;
    bool disable_culling = false;
    bool light = false;
    bool sun_light = false;
    bool instance_rendering = false;
    std::uint8_t color_attachment_count = 0;
    std::array<ColorChannelMask, 0x5> color_masks{ALL_COLOR_CHANNELS, ALL_COLOR_CHANNELS, ALL_COLOR_CHANNELS, ALL_COLOR_CHANNELS, ALL_COLOR_CHANNELS};

    bool is_additive_blend() const;
    bool is_multiplicative_blend() const;
    bool is_alpha_blend() const;
    bool is_additive_alpha_blend() const;
    bool is_premultiplied_blend() const;
    bool requires_shader_reflection() const;
    TextureBinding& add_texture(std::int32_t unit);
    bool blends(BlendFactor source, BlendFactor destination) const;
};
}
