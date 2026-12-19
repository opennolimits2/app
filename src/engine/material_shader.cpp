#include "engine/material_shader.hpp"

#include "engine/allege.hpp"
#include "engine/csv_helper.hpp"
#include "engine/environment_state.hpp"
#include "engine/environment_state_less.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_pass.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_shader_conversion.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/shader_defines.hpp"
#include "engine/shader_preprocessor.hpp"
#include "engine/shader_program.hpp"
#include "engine/shader_source.hpp"
#include "engine/text_format.hpp"
#include "engine/vertex_attribute_arrays.hpp"
#include "engine/vertex_elements.hpp"
#include "engine/vertex_format.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr std::uint32_t double_sided_material_flag = 0x80;
constexpr std::uint32_t transparent_flag = 0x2;
constexpr std::uint32_t alpha_test_flag = 0x1;
constexpr std::uint32_t detect_alpha_flag = 0x4;
constexpr std::uint32_t clamp_texture_flag = 0x40;
constexpr std::uint32_t mask_sun_with_vertex_alpha_material_flag = 0x100;
constexpr std::uint32_t no_render_material_flag = 0x4000;
constexpr std::uint32_t lighting_model_flags = 0x30000;
constexpr std::uint32_t specular_glossiness_material_flag = 0x20000;
constexpr std::uint32_t white_texture_color_flag = 0x100000;
constexpr std::uint32_t specular_disabled_flags = 0x30000;
constexpr std::uint32_t physically_based_extended_options = 0x40;
constexpr std::uint16_t texture_flags_from_material = 0xfff8;
constexpr std::uint16_t environment_texture_flag = 0x2;
constexpr std::int32_t MAXIMUM_BONES_PER_RENDER_LIST = 0x40;
constexpr std::int32_t NO_UNIT = -1;
constexpr float CHANNEL_SCALE = 255.0f;
constexpr std::size_t UNIT_NAME_SIZE = 0x14;

struct ConversionState {
    JobState& job;
    Material& material;
    FilePath const& directory;
    MaterialTextures const& textures;
    std::shared_ptr<ShaderProgram>& program;
    FilePath texture_path;
    std::string formatted;
    std::uint32_t material_flags = 0;
    bool alpha_test = false;
    bool transparent = false;

    TexUnit* add_material_texture_unit(std::int32_t& unit_index);
    void add_secondary_texture_unit(std::int32_t& unit_index, FilePath const& map);
    void add_main_extra_texture_unit(std::int32_t& unit_index);
    std::int32_t add_surface_unit(std::int32_t& surface_unit);
    void add_occlusion_unit(std::int32_t surface_unit, std::int32_t surface_texture, std::int32_t& occlusion_unit);
    static void append_surface_core(std::string& core, std::string const& surface_vector, std::int32_t surface_unit);
    void convert_physically_based(PackedColor const& color, std::uint32_t lighting_flags);
    void append_formatted(std::string& core);
    void convert_classic(PackedColor const& color, std::uint32_t lighting_flags);
    void add_bump_map();
    void add_emission_map();
};

std::array<char, UNIT_NAME_SIZE> unit_name(std::int32_t unit) {
    std::array<char, UNIT_NAME_SIZE> name{};
    std::snprintf(name.data(), name.size(), "tex%d", unit);
    return name;
}

float channel_fraction(std::uint32_t color, std::uint32_t shift) {
    return static_cast<float>((color >> shift) & 0xff) / CHANNEL_SCALE;
}

TexUnit* ConversionState::add_material_texture_unit(std::int32_t& unit_index) {
    auto* const unit = program->add_tex_unit(&unit_index);
    directory.resolve_relative(material.texture, texture_path);
    auto const material_bits = static_cast<std::uint16_t>(((material_flags >> 2) & 0x6) | ((material_flags >> 5) & 0x1));
    unit->texture_flags = static_cast<std::uint16_t>((unit->texture_flags & texture_flags_from_material) | material_bits);
    unit->internal_format = TextureColorSpace::srgb;
    unit->set_map(texture_path);
    unit->set_tc_gen_base();
    return unit;
}

void ConversionState::add_secondary_texture_unit(std::int32_t& unit_index, FilePath const& map) {
    auto* const unit = program->add_tex_unit(&unit_index);
    directory.resolve_relative(map, texture_path);
    unit->internal_format = TextureColorSpace::linear_rgb;
    unit->set_map(texture_path);
    unit->set_tc_gen_base();
}

void ConversionState::add_main_extra_texture_unit(std::int32_t& unit_index) {
    if (material.main_texture_index() == NO_UNIT) {
        return;
    }
    auto const index = material.main_texture_index();
    if (material.has_extra_texture(index)) {
        program->add_extra_texture_unit(unit_index, index);
    }
}

std::int32_t ConversionState::add_surface_unit(std::int32_t& surface_unit) {
    if (!textures.metallic_roughness_map.text.empty()) {
        if (!program->too_many_tex_units()) {
            add_secondary_texture_unit(surface_unit, textures.metallic_roughness_map);
        }
        return NO_UNIT;
    }
    auto const index = textures.metallic_roughness_map_extra_data;
    if (!material.has_extra_texture(index) || program->too_many_tex_units()) {
        return NO_UNIT;
    }
    program->add_extra_texture_unit(surface_unit, index);
    return index;
}

void ConversionState::add_occlusion_unit(std::int32_t surface_unit, std::int32_t surface_texture, std::int32_t& occlusion_unit) {
    if (!textures.ambient_occlusion_map.text.empty()) {
        if (textures.ambient_occlusion_map.text == textures.metallic_roughness_map.text) {
            occlusion_unit = surface_unit;
            return;
        }
        if (!program->too_many_tex_units()) {
            add_secondary_texture_unit(occlusion_unit, textures.ambient_occlusion_map);
        }
        return;
    }
    auto const index = textures.ambient_occlusion_map_extra_data;
    if (index < 0 || material.extra_texture_count() <= static_cast<std::uint32_t>(index)) {
        return;
    }
    if (index == surface_texture) {
        occlusion_unit = surface_unit;
        return;
    }
    if (material.extra_texture(static_cast<std::size_t>(index))->get() != nullptr) {
        program->add_extra_texture_unit(occlusion_unit, index);
    }
}

void ConversionState::append_surface_core(std::string& core, std::string const& surface_vector, std::int32_t surface_unit) {
    if (surface_unit == NO_UNIT) {
        core += "metallic = ";
        core.append(surface_vector);
        core += ".b; ";
        core += "roughness = ";
        core.append(surface_vector);
        core += ".g; ";
        return;
    }
    auto const name = unit_name(surface_unit);
    core += "metallic = mul(";
    core.append(surface_vector);
    core += ".b, ";
    core += name.data();
    core += ".b); ";
    core += "roughness = mul(";
    core.append(surface_vector);
    core += ".g, ";
    core += name.data();
    core += ".g); ";
}

void ConversionState::convert_physically_based(PackedColor const& color, std::uint32_t lighting_flags) {
    program->set_color_from_standard_lighting();
    program->options |= ShaderProgramOption::linear_shading | ShaderProgramOption::pbr_metallic_workflow;
    program->extended_options |= physically_based_extended_options;
    if ((material.flags & mask_sun_with_vertex_alpha_material_flag) != 0) {
        program->options |= ShaderProgramOption::mask_sun_with_vertex_alpha;
    }
    auto surface_unit = NO_UNIT;
    auto main_unit = NO_UNIT;
    auto occlusion_unit = NO_UNIT;
    std::string surface_vector;
    std::string color_vector;
    Vector4<float> fractions;
    color.linear_fractions(fractions);
    format_text(color_vector, "{%g, %g, %g, %g}", static_cast<double>(fractions.x), static_cast<double>(fractions.y),
                static_cast<double>(fractions.z), static_cast<double>(fractions.w));
    auto const roughness = unit_clamped(material.surface_parameters.y);
    auto const metallic = unit_clamped(material.surface_parameters.x);
    format_text(surface_vector, "{0, %g, %g, 0}", static_cast<double>(roughness), static_cast<double>(metallic));
    if (!material.texture.text.empty()) {
        auto* const unit = add_material_texture_unit(main_unit);
        if ((material.flags & clamp_texture_flag) != 0) {
            unit->wrap_mode = WrapMode::clamp;
        }
    } else {
        add_main_extra_texture_unit(main_unit);
    }
    auto const surface_texture = add_surface_unit(surface_unit);
    add_occlusion_unit(surface_unit, surface_texture, occlusion_unit);
    auto& core = program->shader_core;
    append_surface_core(core, surface_vector, surface_unit);
    if (occlusion_unit != NO_UNIT) {
        auto const name = unit_name(occlusion_unit);
        core += "ambient = ";
        core += name.data();
        core += ".r; ";
    }
    if (main_unit != NO_UNIT) {
        auto const name = unit_name(main_unit);
        core += "result = mul(";
        core.append(color_vector);
        core += ", ";
        core += name.data();
        core += "); ";
    } else {
        core += "result.rgba = ";
        core.append(color_vector);
        core += "; ";
    }
    program->options |= ShaderProgramOption::reflection;
    transparent = (lighting_flags & transparent_flag) != 0;
}

void ConversionState::append_formatted(std::string& core) {
    core.append(formatted.data(), formatted.size());
}

void ConversionState::convert_classic(PackedColor const& color, std::uint32_t lighting_flags) {
    if ((lighting_flags & specular_glossiness_material_flag) != 0) {
        program->options |= ShaderProgramOption::specular_energy_conservation | ShaderProgramOption::reflection;
        program->extended_options |= physically_based_extended_options;
    }
    program->set_color_from_standard_lighting();
    if ((material.flags & mask_sun_with_vertex_alpha_material_flag) != 0) {
        program->options |= ShaderProgramOption::mask_sun_with_vertex_alpha;
    }
    auto const alpha = static_cast<std::uint8_t>(color.channels >> 24);
    program->set_constant_alpha(static_cast<float>(alpha) / CHANNEL_SCALE);
    auto const translucent_color = (color.channels >> 24) < UINT8_MAX;
    program->diffuse_color.x = channel_fraction(color.channels, 0);
    program->diffuse_color.y = channel_fraction(color.channels, 8);
    program->diffuse_color.z = channel_fraction(color.channels, 16);
    if (((material.flags & specular_disabled_flags) != 0)) {
        program->specular_color = {};
        program->shininess = 0;
    } else {
        auto const specular = material.specular_color();
        program->specular_color.x = channel_fraction(specular, 0);
        program->specular_color.y = channel_fraction(specular, 8);
        program->specular_color.z = channel_fraction(specular, 16);
        program->shininess = static_cast<float>(static_cast<std::uint32_t>(material.shininess()));
    }
    program->options |= ShaderProgramOption::custom_material;
    auto main_unit = NO_UNIT;
    auto specular_unit = NO_UNIT;
    auto reflection_unit = NO_UNIT;
    transparent = translucent_color || (lighting_flags & transparent_flag) != 0;
    if (material.main_texture_index() != NO_UNIT) {
        add_main_extra_texture_unit(main_unit);
    } else if (!material.texture.text.empty()) {
        auto* const unit = add_material_texture_unit(main_unit);
        auto const current_flags = material.flags;
        if ((current_flags & clamp_texture_flag) != 0) {
            unit->wrap_mode = WrapMode::clamp;
        }
        if (!alpha_test && !transparent) {
            auto const type = (current_flags & detect_alpha_flag) == 0 ? AlphaType::opaque : unit->detected_alpha_type(job);
            alpha_test = type == AlphaType::binary;
            transparent = type == AlphaType::translucent;
        }
    }
    if (!textures.metallic_roughness_map.text.empty()) {
        add_secondary_texture_unit(specular_unit, textures.metallic_roughness_map);
    } else if (material.has_extra_texture(textures.metallic_roughness_map_extra_data)) {
        program->add_extra_texture_unit(specular_unit, textures.metallic_roughness_map_extra_data);
    }
    auto reflection_strength = 1.0f;
    if (!textures.reflection_map.text.empty()) {
        auto* const unit = program->add_tex_unit(&reflection_unit);
        directory.resolve_relative(textures.reflection_map, texture_path);
        unit->texture_flags |= environment_texture_flag;
        unit->internal_format = TextureColorSpace::srgb;
        unit->set_map(texture_path);
        unit->set_tc_gen_environment();
        reflection_strength = static_cast<float>(textures.reflection_strength) / CHANNEL_SCALE;
    }
    auto& core = program->shader_core;
    core.clear();
    program->options |= ShaderProgramOption::linear_shading;
    if (main_unit != NO_UNIT) {
        format_text(formatted, "tmp0 = mul(color, tex%d); ", main_unit);
        append_formatted(core);
    } else {
        core += "tmp0 = color; ";
    }
    if (reflection_unit != NO_UNIT) {
        format_text(formatted, "tmp1 = mul(tex%d, %g); result.rgb = add(tmp0, tmp1); result.a = tmp0; ", reflection_unit,
                    static_cast<double>(reflection_strength));
        append_formatted(core);
    } else {
        core += "result = tmp0; ";
    }
    if (specular_unit != NO_UNIT) {
        format_text(formatted, "specular = mul(tex%d, specular); smoothness = tex%d.a; ", specular_unit, specular_unit);
        append_formatted(core);
    }
}

void ConversionState::add_bump_map() {
    if (program->too_many_tex_units()) {
        return;
    }
    auto bump_unit = NO_UNIT;
    if (!textures.bump_map.text.empty()) {
        auto const bump_options = textures.bump_map_options;
        if (has_flag(bump_options, BumpMapOption::height_map) && textures.bump_height_scale == 0.0f) {
            return;
        }
        directory.resolve_relative(textures.bump_map, texture_path);
        auto* const unit = program->add_tex_unit(&bump_unit);
        unit->set_map(texture_path);
        unit->set_tc_gen_base();
        if (has_flag(bump_options, BumpMapOption::height_map)) {
            unit->set_bump_height_gloss(textures.bump_height_scale);
        } else {
            unit->set_bump_normal_gloss();
        }
        program->use_bump_lighting();
        return;
    }
    auto const index = textures.bump_map_extra_data;
    if (!material.has_extra_texture(index)) {
        return;
    }
    auto* const unit = program->add_tex_unit(&bump_unit);
    unit->set_texture_handle(index);
    unit->set_tc_gen_base();
    unit->set_bump_normal_gloss();
    program->use_bump_lighting();
    if (has_flag(textures.bump_map_options, BumpMapOption::red_green_normal_map)) {
        unit->normal_map_channels = NormalMapChannels::red_green;
    }
}

void ConversionState::add_emission_map() {
    auto emission_unit = NO_UNIT;
    if (!textures.emission_map.text.empty()) {
        if (program->too_many_tex_units()) {
            return;
        }
        directory.resolve_relative(textures.emission_map, texture_path);
        auto* const unit = program->add_tex_unit(&emission_unit);
        unit->set_map(texture_path);
        unit->set_tc_gen_base();
        unit->internal_format = TextureColorSpace::srgb;
        program->append_emission(emission_unit);
        return;
    }
    auto const index = textures.emission_map_extra_data;
    if (index == NO_UNIT || program->too_many_tex_units() || !material.has_extra_texture(index)) {
        return;
    }
    program->add_extra_texture_unit(emission_unit, index);
    program->append_emission(emission_unit);
}

void convert_material(JobState& job, Material& material, FilePath const& directory, std::shared_ptr<ShaderProgram>& program) {
    auto const* const textures = material.textures == nullptr ? &default_material_textures() : material.textures.get();
    ConversionState state{.job = job, .material = material, .directory = directory, .textures = *textures, .program = program};
    program = make_shader_program();
    program->set_directory(directory);
    program->set_file_path(FilePath("ConvertedFromMaterial"));
    state.material_flags = material.flags;
    auto const occluder = material.is_occluder();
    auto const lighting_flags = material.flags;
    if ((lighting_flags & no_render_material_flag) != 0) {
        program->options |= ShaderProgramOption::no_render;
    }
    PackedColor color{.channels = material.color};
    if ((lighting_flags & white_texture_color_flag) != 0 && !material.texture.text.empty()) {
        color.set_red(UINT8_MAX);
        color.set_green(UINT8_MAX);
        color.set_blue(UINT8_MAX);
    }
    state.alpha_test = (lighting_flags & transparent_flag) == 0 && (lighting_flags & alpha_test_flag) != 0;
    if ((lighting_flags & lighting_model_flags) == 0x10000) {
        state.convert_physically_based(color, lighting_flags);
    } else {
        state.convert_classic(color, lighting_flags);
    }
    state.add_bump_map();
    state.add_emission_map();
    if (state.transparent) {
        program->set_transparency();
        program->sort_order = SortOrder::sort;
        program->options |= ShaderProgramOption::no_shadow_cast;
    } else if (state.alpha_test) {
        program->set_cutout(0.5f);
    }
    if (occluder) {
        program->options |= ShaderProgramOption::occluder;
    }
    material.set_shader_program(program);
}

}

std::shared_ptr<Shader> create_material_shader(JobState& job, Material* material, FilePath const& directory, ShaderDefineSet const* defines,
                                               ShaderFlag* flags, std::int32_t maximum_bone_count) {
    std::shared_ptr<Shader> result;
    if (material == nullptr) {
        return result;
    }
    if ((material->flags & double_sided_material_flag) != 0) {
        *flags |= ShaderFlag::unculled;
    }
    auto const* const source = material->shader_source.get();
    if (source != nullptr && !source->text.empty()) {
        RenderProgramParser parser;
        UniversalRenderProgram render_program;
        render_program.enabled_stages = 0xffff;
        render_program.flags = *flags;
        render_program.max_bone_count = maximum_bone_count;
        ASSERT(static_cast<std::uint32_t>(maximum_bone_count) <= static_cast<std::uint32_t>(MAXIMUM_BONES_PER_RENDER_LIST));
        if (parser.parse(job, source->text.c_str(), source->path, render_program, material, defines)) {
            render_program.finish();
            RendererShaderSetup setup;
            Renderer::instance()->setup_source_shader(job, material, render_program, setup);
            result = create_shader(setup);
        }
        return result;
    }
    auto program = material->shader_program;
    if (program == nullptr) {
        convert_material(job, *material, directory, program);
    }
    if (program == nullptr) {
        return result;
    }
    std::vector<std::string> errors;
    auto* const renderer = Renderer::instance();
    if (!renderer->validate_shader_program(program.get(), errors)) {
        for (auto const& error : errors) {
            add_job_warning_formatted(job, "Shader error: %s", error.c_str());
        }
        return result;
    }
    renderer->prepare_shader_program(program.get());
    RendererShaderSetup setup;
    auto shader_flags = *flags;
    if (renderer->setup_program_shader(job, program.get(), material, directory, &shader_flags, maximum_bone_count, setup)) {
        result = create_shader(setup);
    }
    return result;
}

ShaderSource load_shader_source(JobState& job, FilePath const& path, ShaderDefineSet const* defines) {
    ShaderSource source;
    source.path.assign(path);
    if (!load_text_file(job, path, source.text, true)) {
        source.text.clear();
        return source;
    }
    ShaderPreprocessor preprocessor;
    {
        ShaderDefines platform_defines;
        if (auto* const renderer = Renderer::instance(); renderer != nullptr) {
            if (renderer->get_boolean(RendererBoolean::separate_sampler_registers)) {
                platform_defines.define("NL3D_SEPARATE_SAMPLER_REGISTERS");
            }
            if (screen_texture_flipped()) {
                platform_defines.define("NL3D_NATIVE_VIEWPORT_TOP_DOWN");
            }
            if (!RendererStaticFlags::instance().core_profile_context) {
                platform_defines.define("NL3D_OLD_TEX_FORMATS");
            }
        }
        preprocessor.set_defines(platform_defines);
        if (defines != nullptr) {
            preprocessor.add_defines(defines->vertex);
        }
        if (!preprocessor.process(source.text, source.text, path)) {
            job.add_error(preprocessor.error_text().c_str());
            source.text.clear();
        }
    }
    return source;
}

MaterialTextures const& default_material_textures() {
    static MaterialTextures const textures{};
    return textures;
}

void UniversalRenderProgram::add_pass(std::unique_ptr<RenderPass> pass) {
    if (!pass) {
        return;
    }
    passes.push_back(std::move(pass));
}

void UniversalRenderProgram::add_vertex_element(std::int8_t array, VertexArrayFormat format, std::uint8_t semantic) {
    vertex_format.array_formats[static_cast<std::size_t>(array)] = format;
    vertex_elements.add_element(semantic, false, static_cast<std::uint8_t>(array), VertexElementComponents::all);
}

void UniversalRenderProgram::add_vertex_elements(VertexAttributeArrays& attributes, ShaderFlag const* conversion_flags) {
    if (attributes.position != -1) {
        auto const position = attributes.position;
        auto format = VertexArrayFormat::three_floats;
        auto semantic = Semantic::position;
        switch (attributes.position_encoding) {
        case PositionEncoding::none:
            break;
        case PositionEncoding::back_side:
            format = VertexArrayFormat::four_floats;
            semantic = Semantic::position_with_back_side;
            break;
        case PositionEncoding::autosprite:
            format = VertexArrayFormat::four_floats;
            semantic = Semantic::quad_center;
            break;
        case PositionEncoding::autosprite2:
            format = VertexArrayFormat::four_floats;
            semantic = Semantic::quad_center_with_minor_length;
            break;
        case PositionEncoding::autosprite3:
            semantic = Semantic::conversion_position;
            break;
        }
        vertex_format.position_array = static_cast<std::uint8_t>(position);
        add_vertex_element(position, format, static_cast<std::uint8_t>(semantic));
    }
    if (attributes.autosprite_major_axis != -1) {
        add_vertex_element(attributes.autosprite_major_axis, VertexArrayFormat::four_floats, static_cast<std::uint8_t>(Semantic::quad_major_axis));
    }
    if (attributes.autosprite_minor_axis != -1) {
        add_vertex_element(attributes.autosprite_minor_axis, VertexArrayFormat::three_floats, static_cast<std::uint8_t>(Semantic::quad_minor_axis));
    }
    if (attributes.autosprite_tangent_factors != -1) {
        add_vertex_element(attributes.autosprite_tangent_factors, VertexArrayFormat::four_floats, static_cast<std::uint8_t>(Semantic::quad_tangent_factors));
    }
    if (attributes.autosprite_extra != -1) {
        add_vertex_element(attributes.autosprite_extra, VertexArrayFormat::two_floats, static_cast<std::uint8_t>(Semantic::conversion_plane));
    }
    if (attributes.normal != -1) {
        vertex_format.normal_array = static_cast<std::uint8_t>(attributes.normal);
        add_vertex_element(attributes.normal, VertexArrayFormat::three_floats, static_cast<std::uint8_t>(Semantic::normal));
    }
    if (attributes.color != -1) {
        auto format = VertexArrayFormat::four_normalized_bytes;
        if (has_flag(*conversion_flags, ShaderFlag::float_color)) {
            attributes.flags |= ShaderFlag::float_color;
            format = VertexArrayFormat::four_floats;
        }
        add_vertex_element(attributes.color, format, static_cast<std::uint8_t>(Semantic::color));
    }
    auto const texture_attribute = static_cast<std::uint8_t>(Semantic::first_texture_attribute);
    if (attributes.first_tex_coord != -1) {
        add_vertex_element(attributes.first_tex_coord, VertexArrayFormat::two_floats, static_cast<std::uint8_t>(Semantic::first_texture_coordinate));
    }
    if (attributes.second_tex_coord != -1) {
        add_vertex_element(attributes.second_tex_coord, VertexArrayFormat::two_floats, static_cast<std::uint8_t>(Semantic::second_texture_coordinate));
    }
    if (attributes.third_tex_coord != -1) {
        add_vertex_element(attributes.third_tex_coord, VertexArrayFormat::two_floats, texture_attribute + 1);
    }
    if (attributes.fourth_tex_coord != -1) {
        add_vertex_element(attributes.fourth_tex_coord, VertexArrayFormat::two_floats, texture_attribute + 2);
    }
    if (attributes.additional_coord != -1) {
        add_vertex_element(attributes.additional_coord, VertexArrayFormat::four_normalized_bytes, texture_attribute);
    }
    if (attributes.tangent != -1) {
        add_vertex_element(attributes.tangent, VertexArrayFormat::three_floats, static_cast<std::uint8_t>(Semantic::tangent));
    }
    if (attributes.bitangent != -1) {
        add_vertex_element(attributes.bitangent, VertexArrayFormat::three_floats, static_cast<std::uint8_t>(Semantic::bitangent));
    }
    if (attributes.skinning_weights != -1) {
        vertex_format.skinning_weights_array = static_cast<std::uint8_t>(attributes.skinning_weights);
        add_vertex_element(attributes.skinning_weights, VertexArrayFormat::four_floats, static_cast<std::uint8_t>(Semantic::skinning));
    }
}

UniversalRenderProgram::~UniversalRenderProgram() = default;

void UniversalRenderProgram::finish() {
    for (auto const& pass : passes) {
        std::sort(pass->vertex_environment_states.begin(), pass->vertex_environment_states.end(), EnvironmentStateLess{});
        std::sort(pass->fragment_environment_states.begin(), pass->fragment_environment_states.end(), EnvironmentStateLess{});
    }
}
}
