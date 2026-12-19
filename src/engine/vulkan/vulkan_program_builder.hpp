#pragma once

#include "engine/high_level_shader_description.hpp"
#include "engine/shader_flag.hpp"
#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_render_program.hpp"
#include "engine/vulkan/vulkan_shader.hpp"

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace engine {
namespace lowlevelshader {
enum class ProgramParameterBinding : std::int32_t;
}
struct EnvironmentState;
struct FilePath;
struct JobState;
struct QueueParameter;
struct RenderPass;
struct RenderProgram;
struct RendererShaderSetup;
struct ShaderDefines;
struct ShaderSetupPass;
struct TextureBinding;
struct UniversalRenderProgram;
enum class BlendFactor : std::uint8_t;
enum class CompareFunction : std::uint8_t;
enum class StencilOperation : std::uint8_t;
}

namespace engine::vulkan {

struct VulkanRenderer;

struct VulkanProgramBuilder {
    explicit VulkanProgramBuilder(VulkanRenderer& owner);

    bool build(JobState& job, UniversalRenderProgram const& universal, RenderPass const& pass, RendererShaderSetup& setup, ShaderSetupPass const& pass_setup,
               RenderProgram& commands);

    static VkCompareOp compare_operation(CompareFunction function);
    static VkStencilOp stencil_operation(StencilOperation operation);
    static VkBlendFactor blend_factor(BlendFactor factor);

private:
    static bool is_listed(lowlevelshader::ProgramParameterBinding binding, std::span<lowlevelshader::ProgramParameterBinding const> bindings);
    static VulkanTextureKind texture_kind_of_sampler(std::uint8_t type);
    std::shared_ptr<VulkanShader> load_low_level_shader(JobState& job, ShaderStage stage, FilePath const& path, ShaderDefines& defines, char const* text,
                                                        ShaderFlag flags);
    bool load_high_level_shaders(JobState& job, RenderPass const& pass, std::shared_ptr<VulkanShader>& vertex_shader,
                                 std::shared_ptr<VulkanShader>& fragment_shader);
    static void write_pass_states(RenderPass const& pass, RenderProgram& commands, VulkanRenderProgram& program);
    static void write_texture_bindings(JobState& job, RenderPass const& pass, RendererShaderSetup& setup, RenderProgram& commands, VulkanRenderProgram& program);
    static void write_texture_command(RendererShaderSetup& setup, RenderProgram& commands, TextureBinding const& binding, std::uint32_t unit, bool with_sampler);
    void write_stage_uniforms(VulkanShader const& shader, std::vector<EnvironmentState> const& states, std::vector<QueueParameter> const& queue_parameters,
                              std::uint32_t stage, ShaderFlag flags, RenderProgram& commands, VulkanRenderProgram& program, char const* debug_format) const;
    static void write_state_parameters(VulkanShader const& vertex_shader, VulkanShader const& fragment_shader, VulkanRenderProgram& program);
    static void write_high_level_uniforms(JobState& job, RenderPass const& pass, VulkanRenderProgram& program);

    static constexpr std::uint32_t ENVIRONMENT_BASE_LOCATION = 15;

    VulkanRenderer& renderer;
};

}
