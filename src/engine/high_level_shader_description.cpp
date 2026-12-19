#include "engine/high_level_shader_description.hpp"

#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/material_shader.hpp"
#include "engine/renderer.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/shader_preprocessor.hpp"
#include "engine/shader_program_flags.hpp"
#include "engine/shader_source.hpp"
#include "engine/string_tools.hpp"
#include "engine/universal_render_program.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr std::int32_t POSITION_COMPONENT_COUNT = 4;
constexpr std::int32_t TEXTURE_COORDINATE_COMPONENT_COUNT = 2;
constexpr std::int32_t NO_ARRAY = -1;

}

HighLevelShaderDescription::HighLevelShaderDescription() : content(std::make_unique<HighLevelShaderDescriptionContent>()) {}

HighLevelShaderDescription::~HighLevelShaderDescription() = default;

void HighLevelShaderDescription::set_target(HighLevelShaderLanguage language, char const* name, bool defines_value) {
    auto& target = content->targets.emplace_back();
    target.language = language;
    target.name.assign(name);
    target.defines_value = defines_value;
}

void HighLevelShaderDescription::set_stage_source(ShaderStage stage, std::string const* source) {
    content->stage_at(stage).source = *source;
}

void HighLevelShaderDescription::declare_texture(char const* name) {
    content->declare_texture_of_type(name, HighLevelTextureType::two_dimensional);
}

void HighLevelShaderDescription::declare_multisampled_texture(char const* name) {
    content->declare_texture_of_type(name, HighLevelTextureType::multisampled);
}

void HighLevelShaderDescription::declare_shadow_texture(char const* name) {
    content->declare_texture_of_type(name, HighLevelTextureType::shadow);
}

void HighLevelShaderDescription::declare_attribute(char const* name, std::int32_t component_count) {
    content->attributes.emplace_back(HighLevelShaderVariable{.name = name, .component_count = component_count, .array_size = NO_ARRAY});
    auto const location = static_cast<std::int32_t>(attribute_names.size());
    attribute_names.emplace_back(AttributeName{.name = name, .location = location});
}

void HighLevelShaderDescription::declare_varying(char const* name, std::int32_t component_count, std::int32_t array_size) {
    auto& varyings = content->varyings;
    if (varyings.empty() && (component_count != POSITION_COMPONENT_COUNT || array_size != NO_ARRAY)) {
        throw_runtime_exception("first interpolator must be single vec4 (SV_POSITION)");
    }
    varyings.emplace_back(HighLevelShaderVariable{.name = name, .component_count = component_count, .array_size = array_size});
}

HighLevelConstantBuffer* HighLevelShaderDescription::add_constant_buffer(ShaderStage stage, char const* name) {
    auto& buffer = content->stage_at(stage).constant_buffers.emplace_back();
    buffer.name.assign(name);
    return &buffer;
}

void HighLevelShaderDescription::set_stage_text(ShaderStage stage, std::string const* text) {
    content->stage_at(stage).text = *text;
}

void HighLevelShaderDescription::set_vertex_code(std::string* code) {
    content->vertex.code = std::move(*code);
}

void HighLevelShaderDescription::set_pixel_code(std::string* code, char const* output_name, bool position_from_fragment_coordinate) {
    content->pixel.code = std::move(*code);
    content->pixel.output_name.assign(output_name);
    content->pixel.position_from_fragment_coordinate = position_from_fragment_coordinate;
}

void HighLevelShaderDescription::set_preprocess(bool preprocess) {
    content->preprocess = preprocess;
}

void HighLevelShaderDescription::set_path(FilePath const& path) {
    content->path.assign(path);
}

void HighLevelShaderDescription::move_stage_source(ShaderStage stage, std::string* source) {
    content->stage_at(stage).source = std::move(*source);
}

void HighLevelShaderDescription::set_stage_source_text(ShaderStage stage, char const* source) {
    content->stage_at(stage).source.assign(source);
}

void HighLevelShaderDescription::request_native_viewport_top_down(ShaderStage stage) {
    content->stage_at(stage).requests_native_viewport_top_down = true;
}

void HighLevelShaderDescription::add_stage_define(ShaderStage stage, char const* define) {
    content->stage_at(stage).defines.emplace_back(define);
}

void HighLevelShaderDescription::define_hlsl_vector_types(ShaderStage stage) {
    content->stage_at(stage).defines_hlsl_vector_types = true;
}

void HighLevelShaderDescription::set_stage_flag_two(ShaderStage stage) {
    content->stage_at(stage).flags |= 2;
}

void HighLevelShaderDescription::set_stage_flag_one(ShaderStage stage) {
    content->stage_at(stage).flags |= 1;
}

void HighLevelShaderDescription::set_stage_flag_eight(ShaderStage stage) {
    content->stage_at(stage).flags |= 8;
}

void HighLevelShaderDescription::copy_vertex_code(std::string const& code) {
    content->vertex.code = code;
}

void HighLevelShaderDescription::copy_pixel_code(std::string const& code, char const* output_name, bool position_from_fragment_coordinate) {
    content->pixel.code = code;
    content->pixel.output_name.assign(output_name);
    content->pixel.position_from_fragment_coordinate = position_from_fragment_coordinate;
}

ShaderProgramFlags HighLevelShaderDescription::shader_flags(Renderer* renderer, bool screen_space) const {
    ShaderProgramFlags flags;
    std::int32_t version = 0;
    switch (renderer->shader_platform(&version)) {
    case ShaderPlatform::opengl:
    case ShaderPlatform::vulkan:
        if (screen_space) {
            flags.value = ShaderFlag::screen_space;
        }
        return flags;
    case ShaderPlatform::direct3d_11:
        flags.value = ShaderFlag::direct3d_11_program;
        if (screen_space) {
            flags.value = ShaderFlag::screen_space | ShaderFlag::direct3d_11_program;
        }
        return flags;
    case ShaderPlatform::direct3d_9:
        flags.value = ShaderFlag::direct3d_9_program;
        if (screen_space) {
            flags.value = ShaderFlag::screen_space | ShaderFlag::direct3d_9_program;
        }
        return flags;
    }
    throw_runtime_exception("Unsupported or unknown renderer");
}

void HighLevelShaderDescription::declare_full_screen_vertex() {
    declare_attribute("a_position", POSITION_COMPONENT_COUNT);
    declare_attribute("a_texcoord", TEXTURE_COORDINATE_COMPONENT_COUNT);
    declare_varying("svPosition", POSITION_COMPONENT_COUNT, NO_ARRAY);
    declare_varying("tc0", TEXTURE_COORDINATE_COMPONENT_COUNT, NO_ARRAY);
}

void HighLevelShaderDescription::declare_coverage_interface(std::string const& include_text) {
    declare_texture("depthTex");
    declare_full_screen_vertex();
    add_constant_buffer(ShaderStage::vertex, "VSStates")->declare_uniform("u_invTexSize", NO_ARRAY);
    auto* const pixel_states = add_constant_buffer(ShaderStage::pixel, "PSStates");
    pixel_states->declare_uniform("u_invTexSize", NO_ARRAY);
    pixel_states->declare_uniform("u_depthScreenToPosParm", 3);
    pixel_states->declare_uniform("u_waterClipPlane", NO_ARRAY);
    set_stage_text(ShaderStage::vertex, &include_text);
    set_stage_text(ShaderStage::pixel, &include_text);
    std::string vertex_code("  genMinimizedDepthMapVS(a_position, svPosition, a_texcoord, tc0, u_invTexSize.xy);\n");
    std::string pixel_code("  col = genMinimizedDepthMapPS(depthTex, tc0, u_invTexSize.xy, svPosition.xy, u_depthScreenToPosParm, u_waterClipPlane);\n");
    set_vertex_code(&vertex_code);
    set_pixel_code(&pixel_code, "col", true);
}

std::shared_ptr<Shader> HighLevelShaderDescription::compile_shader(JobState& job, ShaderSource& source) {
    auto flags = shader_flags(Renderer::instance(), true);
    auto const material = Material::create();
    material->set_high_level_program(this);
    material->set_shader_source_moved(source);
    FilePath const directory{};
    return create_material_shader(job, material.get(), directory, nullptr, &flags.value, 0);
}

IntrusivePointer<HighLevelShaderDescription> HighLevelShaderDescription::create(std::string const& vertex_source, std::string const& pixel_source) {
    auto* const program = new HighLevelShaderDescription();
    IntrusivePointer<HighLevelShaderDescription> result(program);
    program->set_target(HighLevelShaderLanguage::hlsl_4_1, "HLSL_4_1", false);
    program->set_target(HighLevelShaderLanguage::hlsl_3_0, "HLSL_3_0", false);
    program->set_target(HighLevelShaderLanguage::glsl_1_50, "GLSL", false);
    program->set_target(HighLevelShaderLanguage::glsl_4_00, "GLSL", false);
    program->set_target(HighLevelShaderLanguage::glsl_4_00, "GLSL_4_0", false);
    program->set_stage_source(ShaderStage::vertex, &vertex_source);
    program->set_stage_source(ShaderStage::pixel, &pixel_source);
    return result;
}

IntrusivePointer<HighLevelShaderDescription> HighLevelShaderDescription::create_stage_only(std::string const& vertex_defines, std::string const& pixel_defines) {
    auto* const program = new HighLevelShaderDescription();
    IntrusivePointer<HighLevelShaderDescription> result(program);
    program->set_target(HighLevelShaderLanguage::hlsl_4_0, "HLSL_4_0", false);
    program->set_target(HighLevelShaderLanguage::hlsl_3_0, "HLSL_3_0", false);
    program->set_target(HighLevelShaderLanguage::glsl_1_50, "GLSL_1_5", false);
    std::string vertex_source("#define COMPILE_VS_ONLY\n");
    vertex_source.append(vertex_defines);
    std::string pixel_source("#define COMPILE_PS_ONLY\n");
    pixel_source.append(pixel_defines);
    program->move_stage_source(ShaderStage::vertex, &vertex_source);
    program->move_stage_source(ShaderStage::pixel, &pixel_source);
    return result;
}

std::vector<std::uint64_t> HighLevelShaderDescription::targets_of_language(std::vector<HighLevelShaderTarget> const& targets, HighLevelShaderLanguage language) {
    std::vector<std::uint64_t> selected;
    std::uint64_t index = 0;
    for (auto const& target : targets) {
        if (target.language == language) {
            selected.push_back(index);
        }
        ++index;
    }
    return selected;
}

HighLevelShaderDescription::LanguageSelection HighLevelShaderDescription::select_language(std::vector<HighLevelShaderTarget> const& targets, Renderer* renderer) {
    std::int32_t version = 0;
    auto const platform = renderer->shader_platform(&version);
    if (platform == ShaderPlatform::direct3d_9) {
        return {.language = HighLevelShaderLanguage::hlsl_3_0, .targets = targets_of_language(targets, HighLevelShaderLanguage::hlsl_3_0)};
    }
    if (platform == ShaderPlatform::direct3d_11) {
        auto hlsl_4_0 = targets_of_language(targets, HighLevelShaderLanguage::hlsl_4_0);
        auto hlsl_4_1 = targets_of_language(targets, HighLevelShaderLanguage::hlsl_4_1);
        if (hlsl_4_1.empty() && !hlsl_4_0.empty()) {
            return {.language = HighLevelShaderLanguage::hlsl_4_0, .targets = std::move(hlsl_4_0)};
        }
        return {.language = HighLevelShaderLanguage::hlsl_4_1, .targets = std::move(hlsl_4_1)};
    }
    auto const vulkan = platform == ShaderPlatform::vulkan;
    if (platform != ShaderPlatform::opengl && !vulkan) {
        throw_runtime_exception("Unsupported or unknown renderer");
    }
    if (vulkan) {
        version = 0x400;
    }
    LanguageSelection const glsl_4_00 = {.language = HighLevelShaderLanguage::glsl_4_00, .version = "#version 400 core\n"};
    LanguageSelection const glsl_3_30 = {.language = HighLevelShaderLanguage::glsl_3_30, .version = "#version 330 core\n"};
    LanguageSelection const glsl_1_50 = {.language = HighLevelShaderLanguage::glsl_1_50, .version = "#version 150 core\n"};
    auto with_targets = [&](LanguageSelection const& selection, std::vector<std::uint64_t>&& selected) {
        if (vulkan && selection.language == HighLevelShaderLanguage::glsl_4_00) {
            return LanguageSelection{.language = HighLevelShaderLanguage::glsl_4_50, .targets = std::move(selected), .version = "#version 450\n"};
        }
        if (vulkan) {
            return LanguageSelection{.language = HighLevelShaderLanguage::glsl_4_50,
                                     .targets = std::move(selected),
                                     .version = selection.language == HighLevelShaderLanguage::glsl_3_30
                                                    ? "#version 330\n#extension GL_ARB_separate_shader_objects : enable\n"
                                                      "#extension GL_ARB_shading_language_420pack : enable\n"
                                                    : "#version 150\n#extension GL_ARB_separate_shader_objects : enable\n"
                                                      "#extension GL_ARB_shading_language_420pack : enable\n#extension GL_ARB_explicit_attrib_location : enable\n"};
        }
        return LanguageSelection{.language = selection.language, .targets = std::move(selected), .version = selection.version};
    };
    if (version >= 0x400) {
        auto selected_1_50 = targets_of_language(targets, HighLevelShaderLanguage::glsl_1_50);
        auto selected_3_30 = targets_of_language(targets, HighLevelShaderLanguage::glsl_3_30);
        auto selected_4_00 = targets_of_language(targets, HighLevelShaderLanguage::glsl_4_00);
        if (selected_4_00.empty() && !selected_3_30.empty()) {
            return with_targets(glsl_3_30, std::move(selected_3_30));
        }
        if (selected_4_00.empty() && !selected_1_50.empty()) {
            return with_targets(glsl_1_50, std::move(selected_1_50));
        }
        return with_targets(glsl_4_00, std::move(selected_4_00));
    }
    if (version < 0x303) {
        return with_targets(glsl_1_50, targets_of_language(targets, HighLevelShaderLanguage::glsl_1_50));
    }
    auto selected_1_50 = targets_of_language(targets, HighLevelShaderLanguage::glsl_1_50);
    auto selected_3_30 = targets_of_language(targets, HighLevelShaderLanguage::glsl_3_30);
    if (selected_3_30.empty() && !selected_1_50.empty()) {
        return with_targets(glsl_1_50, std::move(selected_1_50));
    }
    return with_targets(glsl_3_30, std::move(selected_3_30));
}

GeneratedShaderSources HighLevelShaderDescription::generate_glsl_sources(JobState& job, Renderer* renderer) const {
    GeneratedShaderSources sources;
    std::string version_text;
    std::string target_defines;
    std::string stage_text;
    auto const& content = *this->content;
    auto selection = select_language(content.targets, renderer);
    if (selection.version != nullptr) {
        version_text.append(selection.version);
    }
    std::uint64_t target_index = 0;
    for (auto const& target : content.targets) {
        if (std::find(selection.targets.begin(), selection.targets.end(), target_index) != selection.targets.end()) {
            target_defines.append("#define ");
            target_defines.append(target.name);
            if (target.defines_value) {
                target_defines.append(" 1");
            }
            target_defines.push_back('\n');
        } else if (target.defines_value) {
            target_defines.append("#define ");
            target_defines.append(target.name);
            target_defines.append(" 0\n");
        }
        ++target_index;
    }
    auto const language = selection.language;
    sources.vertex_language = language;
    sources.vertex_flags = content.vertex.flags;
    ShaderPreprocessor preprocessor;
    stage_text = target_defines;
    stage_text.append("#define NL3D_COMPILE_VS 1\n");
    stage_text.append("#define NL3D_COMPILE_PS 0\n");
    stage_text.append(content.vertex.source);
    ensure_trailing_newline(stage_text, false);
    content.vertex.append_texture_declarations(stage_text, language);
    content.vertex.append_constant_buffers(stage_text, language, ShaderStage::vertex);
    content.vertex.append_header_defines(stage_text, language);
    content.append_vertex_main(stage_text, content.vertex, language);
    if (content.preprocess && !preprocess_stage(job, language, preprocessor, stage_text)) {
        sources.vertex_language = HighLevelShaderLanguage::failed;
    }
    sources.vertex_source.reserve(version_text.size() + stage_text.size());
    sources.vertex_source = version_text;
    sources.vertex_source.append(stage_text);
    sources.fragment_language = language;
    sources.fragment_flags = content.pixel.flags;
    stage_text = target_defines;
    stage_text.append("#define NL3D_COMPILE_VS 0\n");
    stage_text.append("#define NL3D_COMPILE_PS 1\n");
    stage_text.append(content.pixel.source);
    ensure_trailing_newline(stage_text, false);
    content.pixel.append_texture_declarations(stage_text, language);
    content.pixel.append_constant_buffers(stage_text, language, ShaderStage::pixel);
    content.pixel.append_header_defines(stage_text, language);
    content.append_pixel_main(stage_text, content.pixel, language);
    if (content.preprocess && !preprocess_stage(job, language, preprocessor, stage_text)) {
        sources.fragment_language = HighLevelShaderLanguage::failed;
    }
    sources.fragment_source.reserve(version_text.size() + stage_text.size());
    sources.fragment_source = version_text;
    sources.fragment_source.append(stage_text);
    return sources;
}
}
