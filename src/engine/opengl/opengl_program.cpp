#include "engine/opengl/environment_state_optimizer_callback.hpp"
#include "engine/opengl/opengl_program.hpp"

#include "engine/allege.hpp"
#include "engine/csv_helper.hpp"
#include "engine/engine_option.hpp"
#include "engine/engine_textures.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/log_function.hpp"
#include "engine/lowlevelshader/low_level_shader_program.hpp"
#include "engine/material_shader.hpp"
#include "engine/opengl/opengl_draw.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/gl_shared_sampler.hpp"
#include "engine/opengl/opengl_texture.hpp"
#include "engine/render_options.hpp"
#include "engine/render_program.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/shader_defines.hpp"
#include "engine/text_format.hpp"
#include "engine/environment_state.hpp"
#include "engine/render_pass.hpp"
#include "engine/texture_binding.hpp"
#include "engine/universal_render_program.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace engine::opengl {
using glsl::ShaderType;

namespace {
using lowlevelshader::ProgramParameterBinding;

constexpr GLint NO_LOCATION = -1;
constexpr std::int32_t MAXIMUM_TEXTURE_SLOT = 0x3e;
constexpr std::size_t MAXIMUM_UNIFORM_GROUPS = 2;
constexpr std::uint32_t MAXIMUM_GROUPED_VECTORS = 0x400;
constexpr std::array OBJECT_STATE_ITEMS = {ProgramParameterBinding::matrix_projection,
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
constexpr std::array NON_OBJECT_STATE_ITEMS = {ProgramParameterBinding::matrix_model_view_projection,
                                               ProgramParameterBinding::matrix_model_view,
                                               ProgramParameterBinding::matrix_model_view_row,
                                               ProgramParameterBinding::matrix_model_view_inverse,
                                               ProgramParameterBinding::matrix_inverse_transpose,
                                               ProgramParameterBinding::matrix_model_view_inverse_transpose_row,
                                               ProgramParameterBinding::light_diffuse,
                                               ProgramParameterBinding::light_ambient,
                                               ProgramParameterBinding::ambient_mask};
constexpr std::array UNWRITTEN_ITEMS = {ProgramParameterBinding::none, ProgramParameterBinding::program_env, ProgramParameterBinding::queue_lod_fade};

bool is_listed(ProgramParameterBinding binding, auto const& bindings) {
    return std::find(bindings.begin(), bindings.end(), binding) != bindings.end();
}

constexpr char PRINTABLE_CHARACTER = 0x21;
constexpr std::array<GLenum, 9> BLEND_FACTORS = {0x1, 0x300, 0x306, 0x302, 0x304, 0x303, 0x301, 0x305, 0x307};
constexpr std::array<TextureParameterMode, 5> SAMPLER_MODES = {TextureParameterMode::plain, TextureParameterMode::plain, TextureParameterMode::plain,
                                                               TextureParameterMode::depth_compare, TextureParameterMode::depth_compare};
constexpr std::array<TextureFilter, 5> SAMPLER_FILTERS = {TextureFilter::linear, TextureFilter::linear, TextureFilter::point, TextureFilter::linear,
                                                         TextureFilter::point};

template <typename Object>
void add_copied_resource(RendererShaderSetup& setup, std::shared_ptr<Object> const& pointer) {
    setup.add_resource(pointer);
}

GLenum compare_function(CompareFunction function) {
    switch (function) {
    case CompareFunction::always:
        return GL_ALWAYS;
    case CompareFunction::equal:
        return GL_EQUAL;
    case CompareFunction::less_equal:
        return GL_LEQUAL;
    case CompareFunction::less:
        return GL_LESS;
    case CompareFunction::not_equal:
        return GL_NOTEQUAL;
    case CompareFunction::greater:
        return GL_GREATER;
    case CompareFunction::greater_equal:
        return GL_GEQUAL;
    }
    throw_runtime_exception("OGL: Unknown compare op enum");
}

GLenum stencil_operation(StencilOperation operation) {
    switch (operation) {
    case StencilOperation::keep:
        return GL_KEEP;
    case StencilOperation::replace:
        return GL_REPLACE;
    case StencilOperation::increment:
        return GL_INCR;
    }
    throw_runtime_exception("OGL: Unknown stencil op enum");
}

GLenum blend_factor(BlendFactor factor) {
    auto const index = static_cast<std::uint32_t>(factor) - 1;
    if (index >= BLEND_FACTORS.size()) {
        return 0;
    }
    return BLEND_FACTORS[index];
}

ShaderType checked_shader_type(ShaderType type) {
    if (type != ShaderType::vertex && type != ShaderType::fragment) {
        throw_runtime_exception("unknown shader type");
    }
    return type;
}

bool same_name(std::string const& first, std::string const& second) {
    return first == second;
}

std::shared_ptr<GL3Program> build_high_level_program(JobState& job, RenderPass const& pass, HighLevelShaderDescription const& description,
                                                     GeneratedShaderSources const& sources, std::vector<std::string> const& names,
                                                     bool report_warnings) {
    std::shared_ptr<GL3Program> result;
    auto const vertex = compile_shader(job, sources.vertex_source, GL_VERTEX_SHADER, report_warnings);
    if (vertex == 0) {
        return result;
    }
    auto const fragment = compile_shader(job, sources.fragment_source, GL_FRAGMENT_SHADER, report_warnings);
    if (fragment == 0) {
        glDeleteShader(vertex);
        return result;
    }
    auto const program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    for (auto const& attribute : description.attribute_names) {
        glBindAttribLocation(program, static_cast<GLuint>(attribute.location), attribute.name.c_str());
    }
    if (!link_program(job, program)) {
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        if (program != 0) {
            release_program_binding();
            glDeleteProgram(program);
        }
        return result;
    }
    std::vector<ProgramUniformBlock> blocks;
    auto const program_uniforms = OpenGLRenderer::instance()->capabilities.separate_shader_objects;
    if (!program_uniforms && current_program != program) {
        current_program = program;
        glUseProgram(program);
    }
    GLint unit = 0;
    for (auto const& name : names) {
        if (!name.empty()) {
            auto const location = glGetUniformLocation(program, name.c_str());
            if (location != NO_LOCATION) {
                if (program_uniforms) {
                    glProgramUniform1i(program, location, unit);
                } else {
                    glUniform1i(location, unit);
                }
            }
        }
        ++unit;
    }
    auto const& bindings = pass.uniform_block_bindings;
    if (!bindings.empty()) {
        auto const count = std::max<std::size_t>(bindings.size(), 1);
        for (std::size_t index = 0; index < count; ++index) {
            auto const& binding = bindings[index];
            auto const duplicate = std::find_if(bindings.begin(), bindings.begin() + static_cast<std::ptrdiff_t>(index),
                                                [&](UniformBlockBinding const& other) { return same_name(other.name, binding.name); });
            if (duplicate != bindings.begin() + static_cast<std::ptrdiff_t>(index)) {
                if (duplicate->state != binding.state) {
                    add_job_warning_formatted(job, "%s", "doubled high level env state item with different state");
                }
                continue;
            }
            auto const location = glGetUniformLocation(program, binding.name.c_str());
            if (location == NO_LOCATION) {
                continue;
            }
            blocks.push_back({.state = binding.state, .location = location, .parameter_index = binding.parameter_index, .parameters = binding.parameters});
        }
    }
    if (!program_uniforms) {
        release_program_binding();
    }
    auto const vertex_object = make_gl3_shader(vertex);
    auto const fragment_object = make_gl3_shader(fragment);
    result = make_gl3_program(program, &vertex_object, &fragment_object);
    result->uniform_blocks = std::move(blocks);
    return result;
}

PassCommand blend_command(RenderPass const& pass) {
    if (pass.is_additive_blend()) {
        return AdditiveBlendCommand{};
    }
    if (pass.is_multiplicative_blend()) {
        return MultiplicativeBlendCommand{};
    }
    if (pass.is_alpha_blend()) {
        return AlphaBlendCommand{};
    }
    if (pass.is_additive_alpha_blend()) {
        return AdditiveAlphaBlendCommand{};
    }
    if (pass.is_premultiplied_blend()) {
        return PremultipliedBlendCommand{};
    }
    return BlendFunctionCommand{.source = blend_factor(pass.source_blend), .destination = blend_factor(pass.destination_blend)};
}

void write_pass_states(RenderProgram& commands, RenderPass const& pass) {
    auto& pass_commands = commands.pass_commands;
    if (pass.alpha_to_coverage) {
        pass_commands.emplace_back(AlphaToCoverageCommand{});
    }
    if (pass.stencil) {
        pass_commands.emplace_back(StencilCommand{.function = compare_function(pass.stencil_compare),
                                                  .reference = pass.stencil_reference,
                                                  .mask = pass.stencil_mask,
                                                  .fail = stencil_operation(pass.stencil_fail),
                                                  .depth_fail = stencil_operation(pass.stencil_depth_fail),
                                                  .depth_pass = stencil_operation(pass.stencil_depth_pass)});
    }
    if (pass.blend) {
        pass_commands.push_back(blend_command(pass));
    }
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

void write_sampler(OpenGLRenderer& renderer, RendererShaderSetup& setup, RenderProgram& commands, TextureBinding const& binding) {
    auto const filter = static_cast<std::size_t>(binding.filter_level);
    bool locked = false;
    auto* const context = RendererContext::acquire(&renderer, &locked);
    auto const known = filter < SAMPLER_MODES.size();
    auto const mode = known ? SAMPLER_MODES[filter] : TextureParameterMode::plain;
    auto const filter_value = known ? SAMPLER_FILTERS[filter] : TextureFilter::linear;
    auto sampler = obtain_shared_sampler(mode, binding.clamp_s, binding.clamp_t, binding.clamp_r, filter_value, false);
    add_copied_resource(setup, sampler);
    commands.pass_commands.emplace_back(SamplerCommand{.unit = static_cast<std::uint32_t>(binding.unit), .sampler_name = sampler->sampler_name});
    sampler.reset();
    context->release(locked);
}

void write_animated_texture(RendererShaderSetup& setup, RenderProgram& commands, TextureBinding const& binding) {
    auto const& textures = binding.animation_textures;
    auto const sampler = binding.sampler_enabled;
    if (textures.empty()) {
        auto const texture = white_texture();
        if (texture == nullptr) {
            return;
        }
        add_copied_resource(setup, texture);
        commands.pass_commands.emplace_back(
            TextureCommand{.unit = static_cast<std::uint32_t>(binding.unit), .texture = texture.get(), .with_sampler = !sampler});
        return;
    }
    AnimatedTextureCommand command{.unit = static_cast<std::uint32_t>(binding.unit), .with_sampler = !sampler, .frequency = binding.animation_frequency};
    command.textures.reserve(textures.size());
    for (auto const& texture : textures) {
        add_copied_resource(setup, texture);
        command.textures.push_back(texture.get());
    }
    commands.queue_commands.emplace_back(std::move(command));
}

std::uint32_t color_mask_bits(RenderPass const& pass, std::int32_t count) {
    auto bits = ~std::uint32_t{0};
    for (std::int32_t attachment = 0; attachment < count; ++attachment) {
        auto const mask = pass.color_masks[static_cast<std::size_t>(attachment)];
        for (std::uint32_t channel = 0; channel < COLOR_CHANNELS.size(); ++channel) {
            if (!has_flag(mask, COLOR_CHANNELS[channel])) {
                bits -= 1u << (static_cast<std::uint32_t>(attachment) * 4 + channel);
            }
        }
    }
    return bits;
}

void write_queue_parameters(RenderProgram& commands, GL3Program const& program, std::vector<QueueParameter> const& parameters, ShaderType type,
                            ShaderFlag flags, char const* message) {
    for (auto const& parameter : parameters) {
        if (parameter.count < 1) {
            continue;
        }
        ProgramLocation location;
        if (!program.find_queue_location(&location, static_cast<std::int32_t>(parameter.environment_index), type)) {
            continue;
        }
        if (has_flag(flags, ShaderFlag::debug)) {
            log_detail(message, parameter.environment_index, parameter.parameter_index, parameter.count, location.element_location);
        }
        commands.queue_commands.emplace_back(EntityParametersCommand{.first = parameter.parameter_index,
                                                                     .count = static_cast<std::uint32_t>(parameter.count),
                                                                     .array = static_cast<std::uint32_t>(type),
                                                                     .destination = location.uniform_array_index});
    }
}

}

bool OpenGLRenderer::create_high_level_program(JobState& job, RenderPass const& pass, RendererShaderSetup const& setup, std::shared_ptr<GL3Program>& program) {
    std::vector<std::string> names;
    names.reserve(pass.texture_bindings.size());
    for (auto const& binding : pass.texture_bindings) {
        names.push_back(binding.name);
    }
    auto* const description = pass.high_level_description.get();
    auto* const base = this;
    auto const sources = description->generate_glsl_sources(job, base);
    if (sources.vertex_language == HighLevelShaderLanguage::failed || sources.fragment_language == HighLevelShaderLanguage::failed) {
        return false;
    }
    bool locked = false;
    auto* const context = RendererContext::acquire(base, &locked);
    auto const report_warnings = has_flag(setup.flags, ShaderFlag::report_warnings);
    program = build_high_level_program(job, pass, *description, sources, names, report_warnings);
    auto const created = program != nullptr;
    if (!created) {
        job.add_error("OGL: Required shader files could not be loaded");
    }
    context->release(locked);
    return created;
}

bool OpenGLRenderer::load_low_level_pass_program(JobState& job, RenderPass const& pass, RendererShaderSetup const& setup,
                                                 std::shared_ptr<GL3Program>& program) {
    auto vertex_defines = pass.vertex_defines;
    auto fragment_defines = pass.fragment_defines;
    Renderer::define_deferred_normal_factor(vertex_defines, fragment_defines);
    if (get_boolean(RendererBoolean::texture_fetch)) {
        vertex_defines.define("NL3D_SUPPORTS_TEXTURE_FETCH");
        fragment_defines.define("NL3D_SUPPORTS_TEXTURE_FETCH");
    }
    auto const flags = setup.flags;
    program = load_low_level_program(job, pass, vertex_defines, pass.vertex_text.c_str(), pass.fragment_path, fragment_defines, &flags,
                                     pass.fragment_text.c_str());
    auto const created = program != nullptr;
    if (!created) {
        job.add_error("Required shader files could not be loaded");
    }
    return created;
}

void OpenGLRenderer::write_texture_binding(RendererShaderSetup& setup, RenderProgram& commands, TextureBinding const& binding) {
    auto const unit = binding.unit;
    if (unit == -1) {
        return;
    }
    auto const sampler = binding.sampler_enabled;
    if (sampler) {
        write_sampler(*this, setup, commands, binding);
    }
    auto const queued_unit = static_cast<std::uint32_t>(unit);
    switch (binding.type) {
    case TextureBindingType::animated:
        write_animated_texture(setup, commands, binding);
        break;
    case TextureBindingType::queued_texture:
        commands.queue_commands.emplace_back(EntityVideoTextureCommand{.unit = queued_unit, .with_sampler = !sampler, .value = binding.value});
        break;
    case TextureBindingType::texture_slot: {
        auto const slot = binding.value;
        if (slot > static_cast<std::uint32_t>(MAXIMUM_TEXTURE_SLOT)) {
            break;
        }
        commands.pass_commands.emplace_back(TextureSlotCommand{.unit = queued_unit, .slot = slot, .with_sampler = !sampler});
        break;
    }
    case TextureBindingType::texture:
        if (binding.texture == nullptr) {
            break;
        }
        add_copied_resource(setup, binding.texture);
        commands.pass_commands.emplace_back(TextureCommand{.unit = queued_unit, .texture = binding.texture.get(), .with_sampler = !sampler});
        if (binding.secondary_texture != nullptr) {
            add_copied_resource(setup, binding.secondary_texture);
        }
        break;
    case TextureBindingType::queued_pair:
        commands.queue_commands.emplace_back(
            EntityTextureCommand{.unit = queued_unit, .with_sampler = !sampler, .value = binding.value, .flags = binding.flags});
        break;
    case TextureBindingType::queued_unit:
        commands.queue_commands.emplace_back(ObjectTextureCommand{.unit = queued_unit, .with_sampler = !sampler});
        break;
    default:
        break;
    }
}

void OpenGLRenderer::write_draw(RendererShaderSetup& setup, RenderProgram& commands, RenderPass const& pass, std::shared_ptr<GL3Program> const& program,
                                ShaderFlag flags) {
    auto& draw = commands.draw;
    draw.depth_function = compare_function(pass.depth_compare);
    auto const attachments = pass.color_attachment_count;
    std::int32_t maximum = 1;
    get_integer(RendererInteger::maximum_color_attachments, &maximum);
    maximum = maximum < 5 ? maximum : 5;
    auto const count = maximum < static_cast<std::int32_t>(attachments) ? maximum : static_cast<std::int32_t>(attachments);
    draw.color_attachment_count = count;
    draw.color_mask_bits = color_mask_bits(pass, count);
    draw.program_name = program->program_name;
    EnvironmentStateLists lists;
    lists.fragment.assign(pass.fragment_environment_states.begin(), pass.fragment_environment_states.end());
    lists.vertex.assign(pass.vertex_environment_states.begin(), pass.vertex_environment_states.end());
    EnvironmentStateOptimizerCallback const fragment_callback(&program, ShaderType::fragment);
    EnvironmentStateOptimizerCallback const vertex_callback(&program, ShaderType::vertex);
    fragment_callback.optimize(&lists.fragment);
    vertex_callback.optimize(&lists.vertex);
    for (auto const& group : program->uniform_groups) {
        auto const type = checked_shader_type(group.shader_type);
        ASSERT(group.linked_location >= 0);
        draw.uniform_arrays.push_back({.array = static_cast<std::uint32_t>(type),
                                       .location = group.linked_location,
                                       .total_vector_count = group.total_vector_count,
                                       .linked_vector_count = group.linked_vector_count});
    }
    auto const& parameters = program->parameters;
    if (!parameters.empty()) {
        MatrixStateBit request{};
        for (auto const& parameter : parameters) {
            add_matrix_request(0, parameter.state, &request);
        }
        draw.state_matrix_request = request;
        for (auto const& parameter : parameters) {
            draw.state_parameters.push_back({.state = parameter.state, .register_index = parameter.register_index, .register_count = parameter.register_count});
        }
    }
    write_environment_parameters(draw.pass_uniforms, program.get(), true, &lists);
    MatrixStateBit request{};
    for (auto const& group : program->uniform_groups) {
        for (auto const& item : group.items) {
            add_matrix_request(1, item.type, &request);
        }
    }
    draw.object_matrix_request = request;
    write_environment_parameters(draw.object_uniforms, program.get(), false, &lists);
    for (auto const& group : program->uniform_groups) {
        for (auto const& item : group.items) {
            if (item.type != ProgramParameterBinding::queue_lod_fade) {
                continue;
            }
            auto const type = checked_shader_type(group.shader_type);
            if (item.uniform_array_start_index >= group.linked_vector_count) {
                continue;
            }
            commands.queue_commands.emplace_back(FadeCommand{.array = static_cast<std::uint32_t>(type), .destination = item.uniform_array_start_index});
        }
    }
    write_queue_parameters(commands, *program, pass.vertex_queue_parameters, ShaderType::vertex, flags,
                           "VP_QUEUE_PARAM: EnvIndex: %d ParamIndex: %d Count: %d GLLoc: %d\n");
    write_queue_parameters(commands, *program, pass.fragment_queue_parameters, ShaderType::fragment, flags,
                           "FP_QUEUE_PARAM: EnvIndex: %d ParamIndex: %d Count: %d GLLoc: %d\n");
    add_copied_resource(setup, program);
}

void release_program_binding() {
    auto& current = current_program;
    if (current == 0) {
        return;
    }
    ++program_switch_count;
    current = 0;
    glUseProgram(0);
}

GL3Shader::GL3Shader(GLuint name) : shader_name(name) {
    register_renderer_object();
}

GL3Program::GL3Program(GLuint name, std::shared_ptr<GL3Shader> const* vertex, std::shared_ptr<GL3Shader> const* fragment)
    : program_name(name), vertex_shader(*vertex), fragment_shader(*fragment) {
    register_renderer_object();
}

bool GL3Program::find_queue_location(ProgramLocation* location, std::int32_t parameter, ShaderType type) const {
    for (auto const& group : uniform_groups) {
        auto const linked = group.linked_location;
        if (linked == NO_LOCATION || group.shader_type != type) {
            continue;
        }
        for (auto const& item : group.items) {
            if (item.type != ProgramParameterBinding::program_env || item.parameter_index > parameter || item.vector_count + item.parameter_index <= parameter) {
                continue;
            }
            auto const index = item.uniform_array_start_index + (parameter - item.parameter_index);
            location->uniform_array_index = index;
            location->group_location = linked;
            location->element_location = index + linked;
            return true;
        }
    }
    return false;
}

EnvironmentStateOptimizerCallback::EnvironmentStateOptimizerCallback(std::shared_ptr<GL3Program> const* program, ShaderType shader_type)
    : program(program), shader_type(shader_type) {}

bool EnvironmentStateOptimizerCallback::keeps(EnvironmentState const* state) const {
    ProgramLocation location;
    return (*program)->find_queue_location(&location, state->parameter_index, shader_type);
}

bool EnvironmentStateOptimizerCallback::merges(EnvironmentState const* first, EnvironmentState const* second) const {
    ProgramLocation first_location;
    ProgramLocation second_location;
    if (!(*program)->find_queue_location(&first_location, first->parameter_index, shader_type)) {
        return false;
    }
    if (!(*program)->find_queue_location(&second_location, second->parameter_index, shader_type)) {
        return false;
    }
    if (first_location.group_location != second_location.group_location) {
        return false;
    }
    return second_location.uniform_array_index == first->count + first_location.uniform_array_index;
}

std::shared_ptr<GL3Shader> make_gl3_shader(GLuint name) {
    return std::make_shared<GL3Shader>(name);
}

std::shared_ptr<GL3Program> make_gl3_program(GLuint name, std::shared_ptr<GL3Shader> const* vertex, std::shared_ptr<GL3Shader> const* fragment) {
    return std::make_shared<GL3Program>(name, vertex, fragment);
}

void report_shader_log(JobState& job, GLuint shader, GLenum type, bool warning) {
    GLint length = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
    if (length == 0) {
        return;
    }
    std::vector<char> log(static_cast<std::size_t>(static_cast<std::int64_t>(length)));
    glGetShaderInfoLog(shader, length, nullptr, log.data());
    for (GLint index = 0; index < length; ++index) {
        if (static_cast<unsigned char>(log[index]) < static_cast<unsigned char>(PRINTABLE_CHARACTER)) {
            continue;
        }
        auto const* type_name = type == GL_FRAGMENT_SHADER ? "Fragment" : "Unknown";
        if (type == GL_VERTEX_SHADER) {
            type_name = "Vertex";
        }
        job.add_error_formatted("%s shader %s:\n%s\n", type_name, warning ? "warning" : "error", log.data());
        break;
    }
}

GLuint compile_shader(JobState& job, std::string const& source, GLenum type, bool report_warnings) {
    GLint status = 0;
    auto const shader = glCreateShader(type);
    auto const* text = source.c_str();
    glShaderSource(shader, 1, &text, nullptr);
    glCompileShader(shader);
    glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
    if (status == GL_TRUE) {
        if (report_warnings) {
            report_shader_log(job, shader, type, true);
        }
        return shader;
    }
    report_shader_log(job, shader, type, false);
    auto const options = ListingOption{};
    auto const dump = numbered_source(source.c_str(), &options);
    log_detail("ErrorDump...\n%s\n...ErrorDump\n", dump.c_str());
    glDeleteShader(shader);
    return 0;
}

bool link_program(JobState& job, GLuint program) {
    GLint status = 0;
    glLinkProgram(program);
    glGetProgramiv(program, GL_LINK_STATUS, &status);
    auto const linked = status;
    if (linked != GL_TRUE) {
        status = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &status);
        auto const length = status;
        std::vector<char> log(static_cast<std::size_t>(static_cast<std::int64_t>(length)));
        glGetProgramInfoLog(program, length, nullptr, log.data());
        job.add_error_formatted("Link Program Error:\n%s\n", log.data());
    }
    return linked == GL_TRUE;
}

void write_environment_parameters(EnvironmentUniforms& uniforms, GL3Program const* program, bool object_states, EnvironmentStateLists const* lists) {
    auto const& groups = program->uniform_groups;
    ASSERT(groups.size() <= MAXIMUM_UNIFORM_GROUPS);
    for (auto const& group : groups) {
        auto const type = checked_shader_type(group.shader_type);
        UniformArrayGroup written_group{.array = static_cast<std::uint32_t>(type)};
        auto const total = group.total_vector_count;
        ASSERT(total > 0);
        ASSERT(static_cast<std::uint32_t>(total) <= MAXIMUM_GROUPED_VECTORS);
        ASSERT(group.linked_location != NO_LOCATION);
        ASSERT(group.linked_vector_count >= 0);
        ASSERT(static_cast<std::uint32_t>(group.linked_vector_count) <= static_cast<std::uint32_t>(total));
        for (auto const& item : group.items) {
            if (item.type > ProgramParameterBinding::queue_lod_fade) {
                Tools::intern_error("do not check this param here");
            }
            if (is_listed(item.type, OBJECT_STATE_ITEMS)) {
                if (!object_states) {
                    continue;
                }
            } else if (is_listed(item.type, NON_OBJECT_STATE_ITEMS)) {
                if (object_states) {
                    continue;
                }
            } else if (is_listed(item.type, UNWRITTEN_ITEMS)) {
                continue;
            } else {
                Tools::intern_error("do not check this param here");
            }
            if (item.uniform_array_start_index >= group.linked_vector_count) {
                continue;
            }
            written_group.items.push_back({.type = item.type, .destination = item.uniform_array_start_index, .parameter = item.parameter_index});
            ASSERT(item.uniform_array_start_index >= 0);
            ASSERT(item.vector_count > 0);
            ASSERT(item.vector_count + item.uniform_array_start_index <= group.total_vector_count);
        }
        auto const& states = type == ShaderType::vertex ? lists->vertex : lists->fragment;
        for (auto const& environment_state : states) {
            if (is_object_environment_state(environment_state.state) != object_states) {
                continue;
            }
            ProgramLocation location;
            if (!program->find_queue_location(&location, environment_state.parameter_index, group.shader_type)) {
                continue;
            }
            written_group.states.push_back(
                {.destination = location.uniform_array_index, .state = environment_state.state, .parameters = environment_state.parameters});
        }
        if (written_group.items.empty() && written_group.states.empty()) {
            continue;
        }
        uniforms.groups.push_back(std::move(written_group));
    }
    for (auto const& block : program->uniform_blocks) {
        if (is_object_environment_state(block.state) != object_states) {
            continue;
        }
        if (block.location == NO_LOCATION) {
            continue;
        }
        uniforms.locations.push_back({.location = block.location, .state = block.state, .parameters = block.parameters});
    }
}

bool OpenGLRenderer::setup_pass_shader(JobState& job, Material*, UniversalRenderProgram const& universal, RenderPass const& pass,
                                       RendererShaderSetup& setup, void*, RenderProgram& commands) {
    std::shared_ptr<GL3Program> program;
    auto const universal_flags = universal.flags;
    auto const pass_flags = pass.flags;
    if (!modern_profile) {
        job.add_error("OGL: Renderer needs to be OpenGL 3.3 or newer for GLSL support.");
    }
    auto const created = pass.high_level_description.get() == nullptr ? load_low_level_pass_program(job, pass, setup, program)
                                                                       : create_high_level_program(job, pass, setup, program);
    if (!created) {
        return false;
    }
    write_pass_states(commands, pass);
    for (auto const& binding : pass.texture_bindings) {
        write_texture_binding(setup, commands, binding);
    }
    write_draw(setup, commands, pass, program, pass_flags | universal_flags);
    return true;
}
}
