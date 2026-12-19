#include "engine/vulkan/vulkan_program_builder.hpp"

#include "engine/allege.hpp"
#include "engine/engine_textures.hpp"
#include "engine/environment_state.hpp"
#include "engine/glsl/glsl_code_generator.hpp"
#include "engine/glsl/glsl_low_level_shader_program_code_generator.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/material_shader.hpp"
#include "engine/lowlevelshader/low_level_shader_program.hpp"
#include "engine/numbered_source.hpp"
#include "engine/render_pass.hpp"
#include "engine/render_program.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_shader_setup.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/shader_defines.hpp"
#include "engine/shader_setup_pass.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/texture_binding.hpp"
#include "engine/universal_render_program.hpp"
#include "engine/vertex_buffer_bind_setup.hpp"
#include "engine/vulkan/vulkan_environment_state_optimizer_callback.hpp"
#include "engine/vulkan/vulkan_input_layout.hpp"
#include "engine/vulkan/vulkan_renderer.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <utility>

namespace engine::vulkan {

namespace {
using lowlevelshader::ProgramParameterBinding;

constexpr std::array PASS_ITEMS = {ProgramParameterBinding::matrix_projection,
                                   ProgramParameterBinding::matrix_view_projection,
                                   ProgramParameterBinding::matrix_previous_frame_view_projection,
                                   ProgramParameterBinding::matrix_view,
                                   ProgramParameterBinding::eye_to_world3,
                                   ProgramParameterBinding::light_position,
                                   ProgramParameterBinding::material_color,
                                   ProgramParameterBinding::material_workflow,
                                   ProgramParameterBinding::clip_plane,
                                   ProgramParameterBinding::shadow_matrices,
                                   ProgramParameterBinding::shadow_current_light_matrix,
                                   ProgramParameterBinding::shadow_consts,
                                   ProgramParameterBinding::shadow_hq_offsets,
                                   ProgramParameterBinding::shadow_current_light_hq_offsets,
                                   ProgramParameterBinding::view_world_position};
constexpr std::array OBJECT_ITEMS = {ProgramParameterBinding::matrix_model_view_projection,
                                     ProgramParameterBinding::matrix_model_view,
                                     ProgramParameterBinding::matrix_model_view_row,
                                     ProgramParameterBinding::matrix_model_view_inverse,
                                     ProgramParameterBinding::matrix_inverse_transpose,
                                     ProgramParameterBinding::matrix_model_view_inverse_transpose_row,
                                     ProgramParameterBinding::light_diffuse,
                                     ProgramParameterBinding::light_ambient,
                                     ProgramParameterBinding::ambient_mask};
constexpr std::array UNWRITTEN_ITEMS = {ProgramParameterBinding::none, ProgramParameterBinding::program_env, ProgramParameterBinding::queue_lod_fade};
constexpr std::array STATE_BLOCK_PARAMETERS = {ProgramParameterBinding::matrix_projection,
                                               ProgramParameterBinding::matrix_view_projection,
                                               ProgramParameterBinding::matrix_previous_frame_view_projection,
                                               ProgramParameterBinding::matrix_view,
                                               ProgramParameterBinding::eye_to_world3,
                                               ProgramParameterBinding::light_position,
                                               ProgramParameterBinding::clip_plane,
                                               ProgramParameterBinding::ndc_to_window_coordinate_conversion,
                                               ProgramParameterBinding::shadow_matrices,
                                               ProgramParameterBinding::shadow_consts,
                                               ProgramParameterBinding::shadow_hq_offsets,
                                               ProgramParameterBinding::view_world_position,
                                               ProgramParameterBinding::user_vector};

}

VulkanProgramBuilder::VulkanProgramBuilder(VulkanRenderer& owner) : renderer(owner) {}

bool VulkanProgramBuilder::is_listed(lowlevelshader::ProgramParameterBinding binding, std::span<lowlevelshader::ProgramParameterBinding const> bindings) {
    return std::find(bindings.begin(), bindings.end(), binding) != bindings.end();
}

VulkanTextureKind VulkanProgramBuilder::texture_kind_of_sampler(std::uint8_t type) {
    switch (static_cast<glsl::VariableType>(type)) {
    case glsl::VariableType::sampler_cube:
        return VulkanTextureKind::cube;
    case glsl::VariableType::sampler_shadow:
        return VulkanTextureKind::shadow;
    case glsl::VariableType::sampler_2d_ms:
        return VulkanTextureKind::multisampled;
    default:
        return VulkanTextureKind::two_dimensional;
    }
}

VkCompareOp VulkanProgramBuilder::compare_operation(CompareFunction function) {
    switch (function) {
    case CompareFunction::always:
        return VK_COMPARE_OP_ALWAYS;
    case CompareFunction::equal:
        return VK_COMPARE_OP_EQUAL;
    case CompareFunction::less_equal:
        return VK_COMPARE_OP_LESS_OR_EQUAL;
    case CompareFunction::less:
        return VK_COMPARE_OP_LESS;
    case CompareFunction::not_equal:
        return VK_COMPARE_OP_NOT_EQUAL;
    case CompareFunction::greater:
        return VK_COMPARE_OP_GREATER;
    case CompareFunction::greater_equal:
        return VK_COMPARE_OP_GREATER_OR_EQUAL;
    }
    throw RuntimeException("Vulkan: unknown compare op enum", true);
}

VkStencilOp VulkanProgramBuilder::stencil_operation(StencilOperation operation) {
    switch (operation) {
    case StencilOperation::keep:
        return VK_STENCIL_OP_KEEP;
    case StencilOperation::replace:
        return VK_STENCIL_OP_REPLACE;
    case StencilOperation::increment:
        return VK_STENCIL_OP_INCREMENT_AND_CLAMP;
    }
    throw RuntimeException("Vulkan: unknown stencil op enum", true);
}

VkBlendFactor VulkanProgramBuilder::blend_factor(BlendFactor factor) {
    switch (factor) {
    case BlendFactor::one:
        return VK_BLEND_FACTOR_ONE;
    case BlendFactor::source_color:
        return VK_BLEND_FACTOR_SRC_COLOR;
    case BlendFactor::destination_color:
        return VK_BLEND_FACTOR_DST_COLOR;
    case BlendFactor::source_alpha:
        return VK_BLEND_FACTOR_SRC_ALPHA;
    case BlendFactor::destination_alpha:
        return VK_BLEND_FACTOR_DST_ALPHA;
    case BlendFactor::one_minus_source_alpha:
        return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    case BlendFactor::one_minus_source_color:
        return VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
    case BlendFactor::one_minus_destination_alpha:
        return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
    case BlendFactor::one_minus_destination_color:
        return VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
    default:
        return VK_BLEND_FACTOR_ZERO;
    }
}

std::shared_ptr<VulkanShader> VulkanProgramBuilder::load_low_level_shader(JobState& job, ShaderStage stage, FilePath const& path, ShaderDefines& defines,
                                                                          char const* text, ShaderFlag flags) {
    std::shared_ptr<VulkanShader> shader;
    SharedResourceKey key;
    if (!Renderer::build_shader_resource_key(job, stage, path, defines, &flags, key)) {
        return shader;
    }
    shader = get_shared_resource_as<VulkanShader>(key);
    if (shader != nullptr) {
        return shader;
    }
    lowlevelshader::LowLevelShaderProgram program;
    lowlevelshader::LowLevelShaderParser parser;
    parser.add_defines(defines);
    auto const type = stage == ShaderStage::vertex ? lowlevelshader::ProgramType::vertex : lowlevelshader::ProgramType::fragment;
    if (!parser.parse(type, path, static_cast<std::uint8_t>(has_flag(flags, ShaderFlag::debug)), text, program)) {
        job.add_error_formatted("Error in LowLevelShaderProgram...\n%s", parser.error_message.c_str());
        return shader;
    }
    glsl::GLSLGeneratorOptions const options = {.max_color_attachments = 8,
                                                .vulkan = true,
                                                .convert_depth_range = !renderer.negative_one_to_one_depth(),
                                                .environment_range_vectors = static_cast<std::uint32_t>(renderer.frame_ring.environment_range_bytes() /
                                                                                                         sizeof(Vector4<float>)),
                                                .environment_base_location = ENVIRONMENT_BASE_LOCATION};
    glsl::GLSLLowLevelShaderProgramCodeGenerator generator;
    glsl::ShaderReflection reflection;
    std::string source;
    if (!generator.generate(options, program, source, reflection)) {
        job.add_error_formatted("Error in LowLevelShaderProgram...\n%s", generator.error_message.c_str());
        log_source_dump(source);
        return shader;
    }
    if (has_flag(flags, ShaderFlag::debug)) {
        log_source_dump(source);
    }
    auto proxy = VulkanShaderProxy::obtain(stage == ShaderStage::vertex ? VK_SHADER_STAGE_VERTEX_BIT : VK_SHADER_STAGE_FRAGMENT_BIT, source);
    shader = std::make_shared<VulkanShader>(std::move(proxy));
    for (auto const& sampler : program.samplers) {
        if (sampler.unit >= 0 && sampler.unit < static_cast<std::int32_t>(VulkanShader::TEXTURE_UNIT_COUNT)) {
            shader->texture_kinds[static_cast<std::size_t>(sampler.unit)] = texture_kind_of_sampler(sampler.type);
        }
    }
    if (stage == ShaderStage::pixel) {
        for (auto const& output : program.outputs) {
            if (output.binding == lowlevelshader::ProgramOutputBinding::color) {
                shader->color_output_count = std::max(shader->color_output_count, static_cast<std::uint32_t>(output.index + 1));
            }
        }
    }
    for (auto const& binding : reflection.bindings) {
        if (binding.type == glsl::ShaderBindingType::attribute && binding.value >= 0 && binding.value < static_cast<std::int32_t>(Renderer::MAX_VERTEX_ATTRIB_ARRAYS)) {
            shader->attribute_mask |= 1u << binding.value;
        }
    }
    shader->reflection = std::move(reflection);
    register_shared_resource(key, shader);
    return shader;
}

bool VulkanProgramBuilder::load_high_level_shaders(JobState& job, RenderPass const& pass, std::shared_ptr<VulkanShader>& vertex_shader,
                                                   std::shared_ptr<VulkanShader>& fragment_shader) {
    auto const* const description = pass.high_level_description.get();
    auto const sources = description->generate_glsl_sources(job, &renderer);
    if (sources.vertex_language == HighLevelShaderLanguage::failed || sources.fragment_language == HighLevelShaderLanguage::failed) {
        return false;
    }
    if (sources.vertex_language != HighLevelShaderLanguage::glsl_4_50) {
        job.add_error("Vulkan: unsupported shader format");
        return false;
    }
    vertex_shader = std::make_shared<VulkanShader>(VulkanShaderProxy::obtain(VK_SHADER_STAGE_VERTEX_BIT, sources.vertex_source));
    fragment_shader = std::make_shared<VulkanShader>(VulkanShaderProxy::obtain(VK_SHADER_STAGE_FRAGMENT_BIT, sources.fragment_source));
    auto const& textures = description->content->pixel.textures;
    for (std::size_t unit = 0; unit < textures.size() && unit < VulkanShader::TEXTURE_UNIT_COUNT; ++unit) {
        auto kind = VulkanTextureKind::two_dimensional;
        if (textures[unit].type == HighLevelTextureType::shadow) {
            kind = VulkanTextureKind::shadow;
        } else if (textures[unit].type == HighLevelTextureType::multisampled) {
            kind = VulkanTextureKind::multisampled;
        }
        fragment_shader->texture_kinds[unit] = kind;
    }
    auto const attribute_count = std::min<std::size_t>(description->content->attributes.size(), Renderer::MAX_VERTEX_ATTRIB_ARRAYS);
    vertex_shader->attribute_mask = attribute_count == 0 ? 0u : (1u << attribute_count) - 1u;
    return true;
}

void VulkanProgramBuilder::write_pass_states(RenderPass const& pass, RenderProgram& commands, VulkanRenderProgram& program) {
    auto& pass_commands = commands.pass_commands;
    if (pass.stencil) {
        pass_commands.emplace_back(StencilCommand{.function = static_cast<std::uint32_t>(compare_operation(pass.stencil_compare)),
                                                  .reference = pass.stencil_reference,
                                                  .mask = pass.stencil_mask,
                                                  .fail = static_cast<std::uint32_t>(stencil_operation(pass.stencil_fail)),
                                                  .depth_fail = static_cast<std::uint32_t>(stencil_operation(pass.stencil_depth_fail)),
                                                  .depth_pass = static_cast<std::uint32_t>(stencil_operation(pass.stencil_depth_pass))});
    }
    if (pass.blend) {
        program.blend_enabled = true;
        if (pass.is_additive_blend()) {
            program.source_blend = VK_BLEND_FACTOR_ONE;
            program.destination_blend = VK_BLEND_FACTOR_ONE;
        } else if (pass.is_multiplicative_blend()) {
            program.source_blend = VK_BLEND_FACTOR_DST_COLOR;
            program.destination_blend = VK_BLEND_FACTOR_ZERO;
        } else if (pass.is_alpha_blend()) {
            program.source_blend = VK_BLEND_FACTOR_SRC_ALPHA;
            program.destination_blend = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        } else if (pass.is_additive_alpha_blend()) {
            program.source_blend = VK_BLEND_FACTOR_SRC_ALPHA;
            program.destination_blend = VK_BLEND_FACTOR_ONE;
        } else if (pass.is_premultiplied_blend()) {
            program.source_blend = VK_BLEND_FACTOR_ONE;
            program.destination_blend = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        } else {
            program.source_blend = blend_factor(pass.source_blend);
            program.destination_blend = blend_factor(pass.destination_blend);
        }
    }
    program.alpha_to_coverage = pass.alpha_to_coverage;
    if (pass.disable_culling) {
        pass_commands.emplace_back(DisableCullingCommand{});
    }
    if (pass.polygon_offset) {
        pass_commands.emplace_back(PolygonOffsetCommand{});
    }
    if (pass.disable_depth_writes) {
        pass_commands.emplace_back(DisableDepthWritesCommand{});
    }
    auto const& light = pass.light_parameters;
    if (pass.light) {
        pass_commands.emplace_back(LightCommand{.direction = {.x = light[0], .y = light[1], .z = light[2]},
                                                .color = {.x = light[3], .y = light[4], .z = light[5], .w = light[6]}});
    }
    if (pass.sun_light) {
        pass_commands.emplace_back(SunLightCommand{.direction = {.x = light[0], .y = light[1], .z = light[2]}});
    }
}

void VulkanProgramBuilder::write_texture_command(RendererShaderSetup& setup, RenderProgram& commands, TextureBinding const& binding, std::uint32_t unit,
                                                 bool with_sampler) {
    auto const write_white_texture = [&] {
        auto const texture = white_texture();
        if (texture == nullptr) {
            return;
        }
        setup.add_resource(texture);
        commands.pass_commands.emplace_back(TextureCommand{.unit = unit, .texture = texture.get(), .with_sampler = with_sampler});
    };
    switch (binding.type) {
    case TextureBindingType::animated: {
        if (binding.animation_textures.empty()) {
            write_white_texture();
            return;
        }
        AnimatedTextureCommand command{.unit = unit, .with_sampler = with_sampler, .frequency = binding.animation_frequency};
        for (auto const& texture : binding.animation_textures) {
            setup.add_resource(texture);
            command.textures.push_back(texture.get());
        }
        commands.queue_commands.emplace_back(std::move(command));
        return;
    }
    case TextureBindingType::queued_texture:
        commands.queue_commands.emplace_back(EntityVideoTextureCommand{.unit = unit, .with_sampler = with_sampler, .value = binding.value});
        return;
    case TextureBindingType::texture_slot:
        if (binding.value < GLOBAL_TEXTURE_COUNT) {
            commands.pass_commands.emplace_back(TextureSlotCommand{.unit = unit, .slot = binding.value, .with_sampler = with_sampler});
            return;
        }
        write_white_texture();
        return;
    case TextureBindingType::texture:
        if (binding.texture == nullptr) {
            return;
        }
        if (binding.secondary_texture != nullptr) {
            setup.add_resource(binding.secondary_texture);
        }
        setup.add_resource(binding.texture);
        commands.pass_commands.emplace_back(TextureCommand{.unit = unit, .texture = binding.texture.get(), .with_sampler = with_sampler});
        return;
    case TextureBindingType::queued_pair:
        commands.queue_commands.emplace_back(EntityTextureCommand{.unit = unit, .with_sampler = with_sampler, .value = binding.value, .flags = binding.flags});
        return;
    case TextureBindingType::queued_unit:
        commands.queue_commands.emplace_back(ObjectTextureCommand{.unit = unit, .with_sampler = with_sampler});
        return;
    default:
        return;
    }
}

void VulkanProgramBuilder::write_texture_bindings(JobState&, RenderPass const& pass, RendererShaderSetup& setup, RenderProgram& commands,
                                                  VulkanRenderProgram& program) {
    auto const* const description = pass.high_level_description.get();
    for (auto const& binding : pass.texture_bindings) {
        auto unit = binding.unit;
        if (description != nullptr && !binding.name.empty()) {
            auto const& textures = description->content->pixel.textures;
            auto const found = std::find_if(textures.begin(), textures.end(), [&](HighLevelShaderTexture const& texture) { return texture.name == binding.name; });
            unit = found == textures.end() ? -1 : static_cast<std::int32_t>(found - textures.begin());
        }
        if (unit < 0 || unit >= static_cast<std::int32_t>(VulkanShader::TEXTURE_UNIT_COUNT)) {
            log_warning("Vulkan: Ignoring tex state because '%s' not used in shader or no texture unit assigned\n", binding.name.c_str());
            continue;
        }
        auto const texture_unit = static_cast<std::uint32_t>(unit);
        if (binding.sampler_enabled) {
            auto const filter = binding.filter_level;
            auto const point = filter == SamplerFilterType::point || filter == SamplerFilterType::point_shadow;
            program.samplers.push_back({
                .unit = texture_unit,
                .parameters =
                    {
                        .min_filter = point ? VK_FILTER_NEAREST : VK_FILTER_LINEAR,
                        .mag_filter = point ? VK_FILTER_NEAREST : VK_FILTER_LINEAR,
                        .address_modes =
                            {
                                binding.clamp_s ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : VK_SAMPLER_ADDRESS_MODE_REPEAT,
                                binding.clamp_t ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : VK_SAMPLER_ADDRESS_MODE_REPEAT,
                                binding.clamp_r ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : VK_SAMPLER_ADDRESS_MODE_REPEAT,
                            },
                        .compare = filter == SamplerFilterType::linear_shadow || filter == SamplerFilterType::point_shadow,
                        .base_level_only = true,
                    },
            });
        }
        write_texture_command(setup, commands, binding, texture_unit, !binding.sampler_enabled);
    }
}

void VulkanProgramBuilder::write_stage_uniforms(VulkanShader const& shader, std::vector<EnvironmentState> const& states,
                                                std::vector<QueueParameter> const& queue_parameters, std::uint32_t stage, ShaderFlag flags,
                                                RenderProgram& commands, VulkanRenderProgram& program, char const* debug_format) const {
    auto& target = program.stages[stage];
    target.vector_count = std::max(target.vector_count, shader.uniform_vector_count());
    target.pass_uniforms.array = stage;
    target.object_uniforms.array = stage;
    for (auto const& group : shader.reflection.uniform_groups) {
        target.environment_range = target.environment_range || group.environment_range;
        for (auto const& item : group.items) {
            Renderer::add_matrix_request(1, item.type, &program.object_matrix_request);
            if (item.type == ProgramParameterBinding::queue_lod_fade) {
                commands.queue_commands.emplace_back(FadeCommand{.array = stage, .destination = item.uniform_array_start_index});
                continue;
            }
            UniformArrayItem const written = {.type = item.type, .destination = item.uniform_array_start_index, .parameter = item.parameter_index};
            if (is_listed(item.type, PASS_ITEMS)) {
                target.pass_uniforms.items.push_back(written);
            } else if (is_listed(item.type, OBJECT_ITEMS)) {
                target.object_uniforms.items.push_back(written);
            } else if (!is_listed(item.type, UNWRITTEN_ITEMS)) {
                Tools::intern_error("do not check this param here");
            }
        }
    }
    for (auto const& state : states) {
        auto const location = shader.queue_location(state.parameter_index);
        if (!location.has_value()) {
            continue;
        }
        UniformArrayState const written = {.destination = *location, .state = state.state, .parameters = state.parameters};
        if (is_object_environment_state(state.state)) {
            target.pass_uniforms.states.push_back(written);
        } else {
            target.object_uniforms.states.push_back(written);
        }
    }
    for (auto const& parameter : queue_parameters) {
        if (parameter.count < 1) {
            continue;
        }
        auto const location = shader.queue_location(static_cast<std::int32_t>(parameter.environment_index));
        if (!location.has_value()) {
            continue;
        }
        if (has_flag(flags, ShaderFlag::debug)) {
            log_detail(debug_format, parameter.environment_index, parameter.parameter_index, parameter.count, *location);
        }
        commands.queue_commands.emplace_back(EntityParametersCommand{
            .first = parameter.parameter_index, .count = static_cast<std::uint32_t>(parameter.count), .array = stage, .destination = *location});
    }
}

void VulkanProgramBuilder::write_state_parameters(VulkanShader const& vertex_shader, VulkanShader const& fragment_shader, VulkanRenderProgram& program) {
    for (auto const* shader : {&vertex_shader, &fragment_shader}) {
        for (auto const& parameter : shader->reflection.parameters) {
            if (!is_listed(parameter.state, STATE_BLOCK_PARAMETERS)) {
                throw_runtime_exception("unknown global state");
            }
            StateUniformParameter const written = {.state = parameter.state, .register_index = parameter.register_index, .register_count = parameter.register_count};
            if (std::find(program.state_parameters.begin(), program.state_parameters.end(), written) == program.state_parameters.end()) {
                program.state_parameters.push_back(written);
                Renderer::add_matrix_request(0, parameter.state, &program.state_matrix_request);
            }
        }
    }
}

void VulkanProgramBuilder::write_high_level_uniforms(JobState& job, RenderPass const& pass, VulkanRenderProgram& program) {
    auto const& content = *pass.high_level_description->content;
    std::array<HighLevelShaderStage const*, 2> const stages = {&content.vertex, &content.pixel};
    for (std::uint32_t stage = 0; stage < stages.size(); ++stage) {
        auto& target = program.stages[stage];
        target.pass_uniforms.array = stage;
        target.object_uniforms.array = stage;
        for (auto const& buffer : stages[stage]->constant_buffers) {
            std::int32_t size = 0;
            for (auto const& uniform : buffer.uniforms) {
                size += uniform.array_size == -1 ? 1 : uniform.array_size;
            }
            target.vector_count = std::max(target.vector_count, size);
        }
    }
    auto const& bindings = pass.uniform_block_bindings;
    for (std::size_t index = 0; index < bindings.size(); ++index) {
        auto const& binding = bindings[index];
        auto const duplicate = std::find_if(bindings.begin(), bindings.begin() + static_cast<std::ptrdiff_t>(index),
                                            [&](UniformBlockBinding const& other) { return other.name == binding.name; });
        if (duplicate != bindings.begin() + static_cast<std::ptrdiff_t>(index)) {
            if (duplicate->state != binding.state) {
                add_job_warning_formatted(job, "%s", "doubled high level env state item with different state");
            }
            continue;
        }
        if (binding.block_name.empty()) {
            add_job_warning_formatted(job, "%s", "Invalid highlevel env state buffer name");
            continue;
        }
        auto placed = false;
        for (std::uint32_t stage = 0; stage < stages.size(); ++stage) {
            for (auto const& buffer : stages[stage]->constant_buffers) {
                if (buffer.name != binding.block_name) {
                    continue;
                }
                auto const location = buffer.uniform_offset(binding.name);
                if (location == -1) {
                    add_job_warning_formatted(job, "%s", "highlevel env state element name not found in uniform buffer");
                    continue;
                }
                UniformArrayState const written = {.destination = location, .state = binding.state, .parameters = binding.parameters};
                auto& target = program.stages[stage];
                if (is_object_environment_state(binding.state)) {
                    target.pass_uniforms.states.push_back(written);
                } else {
                    target.object_uniforms.states.push_back(written);
                }
                placed = true;
            }
        }
        if (!placed) {
            add_job_warning_formatted(job, "%s", "highlevel env state buffer name not found in description");
        }
    }
}

bool VulkanProgramBuilder::build(JobState& job, UniversalRenderProgram const& universal, RenderPass const& pass, RendererShaderSetup& setup,
                                 ShaderSetupPass const& pass_setup, RenderProgram& commands) {
    auto program = std::make_shared<VulkanRenderProgram>();
    auto const shader_flags = static_cast<ShaderFlag>(static_cast<std::uint32_t>(pass.flags) | static_cast<std::uint32_t>(universal.flags));
    auto const* const description = pass.high_level_description.get();
    std::shared_ptr<VulkanShader> vertex_shader;
    std::shared_ptr<VulkanShader> fragment_shader;
    if (description != nullptr) {
        if (!load_high_level_shaders(job, pass, vertex_shader, fragment_shader)) {
            job.add_error("Vulkan: Required shader files could not be loaded");
            return false;
        }
    } else {
        auto vertex_defines = pass.vertex_defines;
        auto fragment_defines = pass.fragment_defines;
        Renderer::define_deferred_normal_factor(vertex_defines, fragment_defines);
        vertex_defines.define("NL3D_SUPPORTS_TEXTURE_FETCH");
        fragment_defines.define("NL3D_SUPPORTS_TEXTURE_FETCH");
        vertex_shader = load_low_level_shader(job, ShaderStage::vertex, pass.vertex_path, vertex_defines, pass.vertex_text.c_str(), shader_flags);
        fragment_shader = load_low_level_shader(job, ShaderStage::pixel, pass.fragment_path, fragment_defines, pass.fragment_text.c_str(), shader_flags);
        if (vertex_shader == nullptr || fragment_shader == nullptr) {
            job.add_error("Required shader files could not be loaded");
            return false;
        }
    }
    write_pass_states(pass, commands, *program);
    write_texture_bindings(job, pass, setup, commands, *program);
    auto const& bind_setup = *pass_setup.bind_setup;
    auto const input_layout = VulkanInputLayout::for_bind_setup(bind_setup, setup.vertex_format);
    if (description == nullptr && (input_layout.attribute_mask & vertex_shader->attribute_mask) != vertex_shader->attribute_mask) {
        add_job_warning_formatted(job, "In file %s:", pass.vertex_path.text.c_str());
        add_job_warning_formatted(job, "Bind setup (%d) and vertex shader attributes (%d) do not match", static_cast<int>(input_layout.attribute_mask),
                                  static_cast<int>(vertex_shader->attribute_mask));
    }
    program->input_layout = renderer.input_layout_cache.identify(input_layout);
    program->depth_compare = compare_operation(pass.depth_compare);
    auto const attachments = std::min<std::uint32_t>(pass.color_attachment_count, VulkanPipelineKey::MAXIMUM_COLOR_ATTACHMENTS);
    program->color_attachment_count = attachments;
    program->color_write_masks = 0;
    for (std::uint32_t attachment = 0; attachment < attachments; ++attachment) {
        program->color_write_masks |= static_cast<std::uint32_t>(pass.color_masks[attachment]) << (attachment * 4);
    }
    for (std::size_t unit = 0; unit < VulkanShader::TEXTURE_UNIT_COUNT; ++unit) {
        auto const fragment_kind = fragment_shader->texture_kinds[unit];
        program->texture_kinds[unit] = fragment_kind != VulkanTextureKind::none ? fragment_kind : vertex_shader->texture_kinds[unit];
    }
    if (description != nullptr) {
        write_high_level_uniforms(job, pass, *program);
    } else {
        auto vertex_states = pass.vertex_environment_states;
        auto fragment_states = pass.fragment_environment_states;
        VulkanEnvironmentStateOptimizerCallback const vertex_callback(vertex_shader.get());
        VulkanEnvironmentStateOptimizerCallback const fragment_callback(fragment_shader.get());
        vertex_callback.optimize(&vertex_states);
        fragment_callback.optimize(&fragment_states);
        write_state_parameters(*vertex_shader, *fragment_shader, *program);
        write_stage_uniforms(*vertex_shader, vertex_states, pass.vertex_queue_parameters, VulkanRenderProgram::VERTEX_STAGE, shader_flags, commands, *program,
                             "VP_QUEUE_PARAM: EnvIndex: %d ParamIndex: %d Count: %d BufferLoc: %d\n");
        write_stage_uniforms(*fragment_shader, fragment_states, pass.fragment_queue_parameters, VulkanRenderProgram::FRAGMENT_STAGE, shader_flags, commands,
                             *program, "FP_QUEUE_PARAM: EnvIndex: %d ParamIndex: %d Count: %d BufferLoc: %d\n");
    }
    setup.add_resource(vertex_shader);
    setup.add_resource(fragment_shader);
    program->vertex_shader = std::move(vertex_shader);
    program->fragment_shader = std::move(fragment_shader);
    renderer.pipeline_cache.prepare(frame_buffer_usage(pass_setup.pass_flags), *program, input_layout);
    commands.native_draw.program = std::move(program);
    return true;
}

}
