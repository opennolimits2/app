#include "engine/shader_program.hpp"

#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/csv_helper.hpp"
#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/material_loader.hpp"
#include "engine/material_shader.hpp"
#include "engine/numbered_source.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_shader_conversion.hpp"
#include "engine/shader_core.hpp"
#include "engine/shader_parser.hpp"
#include "engine/string_tools.hpp"
#include "engine/text_format.hpp"
#include "engine/unit_interval.hpp"
#include "engine/universal_render_program.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

ShaderProgram::ShaderProgram() {
    reset();
}

ShaderProgram::~ShaderProgram() = default;

std::shared_ptr<ShaderProgram> make_shader_program() {
    return std::make_shared<ShaderProgram>();
}

std::shared_ptr<ShaderProgram> ShaderProgram::clone() const {
    auto result = std::make_shared<ShaderProgram>();
    auto* const program = result.get();
    program->options = options;
    program->extended_options = extended_options;
    program->render_path = render_path;
    program->sort_order = sort_order;
    program->deform_vertices_stage_count = deform_vertices_stage_count;
    if (deform_vertices_stage_count >= 1) {
        std::copy_n(deform_vertices_stages.begin(), static_cast<std::uint8_t>(deform_vertices_stage_count), program->deform_vertices_stages.begin());
    }
    program->color_write_mask = color_write_mask;
    program->alpha_reference = alpha_reference;
    program->depth_function = depth_function;
    program->transparency_mode = transparency_mode;
    program->source_blend_factor = source_blend_factor;
    program->destination_blend_factor = destination_blend_factor;
    program->diffuse_color = diffuse_color;
    program->specular_color = specular_color;
    program->shininess = shininess;
    for (std::size_t index = 0; index < program->reflection_cube_map_faces.size(); ++index) {
        program->reflection_cube_map_faces[index].assign(reflection_cube_map_faces[index]);
    }
    program->z_feather_fade_distance = z_feather_fade_distance;
    program->metallic = metallic;
    program->fresnel_variable = fresnel_variable;
    program->fresnel_constant = fresnel_constant;
    program->roughness = roughness;
    program->tex_unit_count = tex_unit_count;
    for (std::size_t index = 0; index < program->tex_units.size(); ++index) {
        if (program != this) {
            program->tex_units[index].files.assign(tex_units[index].files.begin(), tex_units[index].files.end());
        }
        program->tex_units[index].copy_fields_from(tex_units[index]);
    }
    program->shader_core = shader_core;
    program->color_parameters = color_parameters;
    program->alpha_parameters = alpha_parameters;
    program->color_source = color_source;
    program->color_wave_function = color_wave_function;
    program->alpha_source = alpha_source;
    program->alpha_wave_function = alpha_wave_function;
    for (std::size_t index = 0; index < program->footstep_sounds.size(); ++index) {
        program->footstep_sounds[index].assign(footstep_sounds[index]);
    }
    program->fallback.assign(fallback);
    program->description = description;
    program->preview.assign(preview);
    return result;
}

void ShaderProgram::reset() {
    options = ShaderProgramOption{};
    extended_options = 0;
    render_path = RenderPath::standard;
    sort_order = SortOrder::automatic;
    deform_vertices_stage_count = 0;
    for (auto& stage : deform_vertices_stages) {
        stage.reset();
    }
    color_write_mask = ALL_COLOR_CHANNELS;
    alpha_reference = 0.5f;
    depth_function = CompareFunction::less_equal;
    transparency_mode = TransparencyMode::opaque;
    source_blend_factor = BlendFactor::one;
    destination_blend_factor = BlendFactor::zero;
    diffuse_color = {.x = 1, .y = 1, .z = 1};
    specular_color = {.x = 1, .y = 1, .z = 1};
    shininess = 0;
    for (auto& face : reflection_cube_map_faces) {
        face.clear();
    }
    z_feather_fade_distance = 1;
    metallic = 0;
    fresnel_variable = 1;
    fresnel_constant = 0;
    roughness = 1;
    reset_tex_units();
    for (auto& sound : footstep_sounds) {
        sound.clear();
    }
    fallback.clear();
    description.clear();
    preview.clear();
    shader_core.clear();
    color_source = ColorSource::constant;
    color_wave_function = WaveFunction::sine;
    alpha_source = AlphaSource::constant;
    alpha_wave_function = WaveFunction::sine;
    color_parameters = {.x = 1, .y = 1, .z = 1, .w = 0};
    alpha_parameters = {.x = 1, .y = 0, .z = 0, .w = 0};
}

void ShaderProgram::shrink_to_fit() {
    file_path.text.shrink_to_fit();
    directory.text.shrink_to_fit();
    description.shrink_to_fit();
    preview.text.shrink_to_fit();
    fallback.text.shrink_to_fit();
    for (auto& sound : footstep_sounds) {
        sound.text.shrink_to_fit();
    }
    for (auto& face : reflection_cube_map_faces) {
        face.text.shrink_to_fit();
    }
    for (auto& unit : tex_units) {
        unit.files.shrink_to_fit();
        for (auto& file : unit.files) {
            file.text.shrink_to_fit();
        }
    }
    std::string{shader_core}.swap(shader_core);
}

void ShaderProgram::reset_with_default_options() {
    reset();
    options |= ShaderProgramOption::no_render | ShaderProgramOption::no_fog | ShaderProgramOption::non_solid | ShaderProgramOption::no_shadow_receive |
               ShaderProgramOption::no_shadow_cast | ShaderProgramOption::no_pixel_clip | ShaderProgramOption::no_editor_render;
}

void ShaderProgram::reset_tex_units() {
    for (auto& unit : tex_units) {
        unit.reset();
    }
    tex_unit_count = 0;
}

void ShaderProgram::set_file_path(FilePath const& path) {
    file_path.assign(path);
}

void ShaderProgram::set_directory(FilePath const& path) {
    directory.assign(path);
}

bool ShaderProgram::has_footstep_sounds() const {
    for (auto const& sound : footstep_sounds) {
        if (sound.text.empty()) {
            return false;
        }
    }
    return true;
}

bool ShaderProgram::supports_instancing() const {
    auto has_autosprite = false;
    auto has_autosprite2 = false;
    for (std::int32_t index = 0; index < deform_vertices_stage_count; ++index) {
        auto type = deform_vertices_stages[static_cast<std::size_t>(index)].type;
        if (type == DeformVerticesType::plant) {
            continue;
        }
        if (type == DeformVerticesType::autosprite2) {
            has_autosprite2 = true;
            continue;
        }
        if (type != DeformVerticesType::autosprite) {
            return false;
        }
        has_autosprite = true;
    }
    if (tex_unit_count < 1 || has_autosprite2 || has_autosprite) {
        return true;
    }
    for (std::int32_t unit = 0; unit < tex_unit_count; ++unit) {
        if (tex_units[static_cast<std::size_t>(unit)].source == TexUnitSource::map_sprite_lod) {
            return false;
        }
    }
    return true;
}

void ShaderProgram::generate_default_shader_core(std::string& core) const {
    core.clear();
    if (tex_unit_count == 0) {
        return;
    }
    std::string specular_line;
    std::string expression;
    auto has_expression = false;
    auto const pbr = has_flag(options, ShaderProgramOption::pbr_metallic_workflow);
    for (std::int64_t unit = 0; unit < tex_unit_count; ++unit) {
        auto const& tex_unit = tex_units[static_cast<std::size_t>(unit)];
        auto const bump_mode = tex_unit.bump_mode;
        if (bump_mode == BumpMode::normal_gloss || bump_mode == BumpMode::height_gloss) {
            if (pbr || tex_unit.source == TexUnitSource::water_normal_map) {
                continue;
            }
            format_text(specular_line, "specular = mul(specular, tex%d.a);\n", static_cast<std::int32_t>(unit));
            core.append(specular_line.data(), specular_line.size());
            continue;
        }
        if (bump_mode != BumpMode::none) {
            continue;
        }
        if (!has_expression) {
            format_text(expression, "mul(tex%d, color)", static_cast<std::int32_t>(unit));
            has_expression = true;
            continue;
        }
        core.append("tmp0 = ");
        core.append(expression.data(), expression.size());
        core.append(";\n");
        format_text(expression, "mul(tex%d, tmp0)", static_cast<std::int32_t>(unit));
    }
    if (!has_expression) {
        return;
    }
    core.append("result = ");
    core.append(expression.data(), expression.size());
    core.append(";\n");
}

void ShaderProgram::set_constant_color(float red, float green, float blue) {
    color_parameters = {
        .x = clamp_to_unit_interval(red),
        .y = clamp_to_unit_interval(green),
        .z = clamp_to_unit_interval(blue),
        .w = 0,
    };
    color_source = ColorSource::constant;
    color_wave_function = WaveFunction::sine;
}

void ShaderProgram::set_constant_alpha(float alpha) {
    alpha_parameters = {.x = clamp_to_unit_interval(alpha), .y = 0, .z = 0, .w = 0};
    alpha_source = AlphaSource::constant;
    alpha_wave_function = WaveFunction::sine;
}

void ShaderProgram::set_color_from_standard_lighting() {
    color_parameters = {.x = 1, .y = 1, .z = 1, .w = 0};
    color_source = ColorSource::standard_lighting;
    color_wave_function = WaveFunction::sine;
}

void ShaderProgram::set_color_from_bump_lighting() {
    color_parameters = {.x = 1, .y = 1, .z = 1, .w = 0};
    color_source = ColorSource::bump_lighting;
    color_wave_function = WaveFunction::sine;
}

void ShaderProgram::set_color_from_vertex() {
    color_parameters = {.x = 1, .y = 1, .z = 1, .w = 0};
    color_source = ColorSource::vertex;
    color_wave_function = WaveFunction::sine;
}

void ShaderProgram::set_alpha_from_vertex() {
    alpha_parameters = {.x = 1, .y = 0, .z = 0, .w = 0};
    alpha_source = AlphaSource::vertex;
    alpha_wave_function = WaveFunction::sine;
}

void ShaderProgram::set_alpha(AlphaSource source, float parameter) {
    alpha_parameters = {.x = parameter, .y = 0, .z = 0, .w = 0};
    alpha_source = source;
    alpha_wave_function = WaveFunction::sine;
}

void ShaderProgram::apply_alpha(float alpha) {
    if (alpha != 1.0f) {
        set_transparency();
    }
    set_constant_alpha(alpha);
}

void ShaderProgram::clear_z_feather() {
    options &= ~(ShaderProgramOption::z_feather | ShaderProgramOption::z_feather_autoscale);
    z_feather_fade_distance = 1;
}

void ShaderProgram::set_color_from_constant_lighting() {
    color_parameters = {.x = 1, .y = 1, .z = 1, .w = 0};
    color_source = ColorSource::constant_lighting;
    color_wave_function = WaveFunction::sine;
}

void ShaderProgram::set_color_from_entity() {
    color_parameters = {.x = 1, .y = 1, .z = 1, .w = 0};
    color_source = ColorSource::entity;
    color_wave_function = WaveFunction::sine;
}

void ShaderProgram::set_color_from_wave(WaveFunction function, float base, float amplitude, float phase, float frequency) {
    color_source = ColorSource::wave;
    color_wave_function = function;
    color_parameters = {.x = base, .y = amplitude, .z = phase, .w = frequency};
}

void ShaderProgram::set_alpha_from_wave(WaveFunction function, float base, float amplitude, float phase, float frequency) {
    alpha_source = AlphaSource::wave;
    alpha_wave_function = function;
    alpha_parameters = {.x = base, .y = amplitude, .z = phase, .w = frequency};
}

void ShaderProgram::set_color_parameters(float first, float second, float third, float fourth) {
    color_parameters = {.x = first, .y = second, .z = third, .w = fourth};
}

void ShaderProgram::set_alpha_parameters(float first, float second, float third, float fourth) {
    alpha_parameters = {.x = first, .y = second, .z = third, .w = fourth};
}

void ShaderProgram::set_opaque() {
    transparency_mode = TransparencyMode::opaque;
    source_blend_factor = BlendFactor::one;
    destination_blend_factor = BlendFactor::zero;
}

void ShaderProgram::set_cutout(float reference) {
    transparency_mode = TransparencyMode::cutout;
    source_blend_factor = BlendFactor::one;
    destination_blend_factor = BlendFactor::zero;
    alpha_reference = reference;
}

void ShaderProgram::set_transparency() {
    transparency_mode = TransparencyMode::transparency;
    source_blend_factor = BlendFactor::one;
    destination_blend_factor = BlendFactor::zero;
}

void ShaderProgram::set_fade() {
    transparency_mode = TransparencyMode::fade;
    source_blend_factor = BlendFactor::one;
    destination_blend_factor = BlendFactor::zero;
}

void ShaderProgram::set_add() {
    transparency_mode = TransparencyMode::add;
    source_blend_factor = BlendFactor::one;
    destination_blend_factor = BlendFactor::zero;
}

void ShaderProgram::set_custom_blend(BlendFactor source, BlendFactor destination) {
    auto opaque = destination == BlendFactor::zero && source == BlendFactor::one;
    transparency_mode = opaque ? TransparencyMode::opaque : TransparencyMode::custom;
    source_blend_factor = source;
    destination_blend_factor = destination;
}

void ShaderProgram::set_depth_function_always() {
    depth_function = CompareFunction::always;
}

void ShaderProgram::increment_tex_unit_count() {
    if (tex_unit_count > 3) {
        return;
    }
    tex_unit_count = static_cast<std::int8_t>(tex_unit_count + 1);
}

void ShaderProgram::decrement_tex_unit_count() {
    auto count = tex_unit_count - 1;
    if (count < 0) {
        return;
    }
    tex_unit_count = static_cast<std::int8_t>(count);
}

TexUnit* ShaderProgram::tex_unit(std::int32_t unit) {
    ASSERT(static_cast<std::uint32_t>(unit) < tex_units.size());
    if (!(tex_unit_count > unit)) {
        tex_unit_count = static_cast<std::int8_t>(unit + 1);
    }
    return &tex_units[static_cast<std::uint32_t>(unit)];
}

TexUnit* ShaderProgram::add_tex_unit(std::int32_t* unit) {
    std::int32_t index = tex_unit_count;
    ASSERT(index < static_cast<std::int32_t>(tex_units.size()));
    tex_unit_count = static_cast<std::int8_t>(index + 1);
    *unit = index;
    return &tex_units[static_cast<std::size_t>(index)];
}

void ShaderProgram::add_extra_texture_unit(std::int32_t& unit_index, std::int32_t texture) {
    auto* const unit = add_tex_unit(&unit_index);
    unit->set_texture_handle(texture);
    unit->set_tc_gen_base();
}

bool ShaderProgram::too_many_tex_units() const {
    return tex_unit_count >= static_cast<std::int32_t>(tex_units.size());
}

void ShaderProgram::use_bump_lighting() {
    set_color_from_bump_lighting();
    if (has_flag(options, ShaderProgramOption::reflection)) {
        options = (options & ~ShaderProgramOption::any_reflection) | ShaderProgramOption::bump_reflection;
    }
}

void ShaderProgram::append_emission(std::int32_t emission_unit) {
    std::string text;
    format_text(text, "emission = tex%d; ", emission_unit);
    shader_core += text;
}

void ShaderProgram::set_deform_vertices_stage_count(std::int32_t count) {
    ASSERT(static_cast<std::uint32_t>(count) < 4);
    deform_vertices_stage_count = static_cast<std::int8_t>(count);
}

bool parse_wave_function(std::string const& name, std::string const& text, WaveFunction& function) {
    struct NamedFunction {
        char const* text;
        WaveFunction function;
    };
    static constexpr std::array NAMED_FUNCTIONS = {
        NamedFunction{.text = "sine", .function = WaveFunction::sine},
        NamedFunction{.text = "triangle", .function = WaveFunction::triangle},
        NamedFunction{.text = "square", .function = WaveFunction::square},
        NamedFunction{.text = "sawtooth", .function = WaveFunction::sawtooth},
        NamedFunction{.text = "inversesawtooth", .function = WaveFunction::inverse_sawtooth},
        NamedFunction{.text = "cosine", .function = WaveFunction::cosine},
    };
    for (auto const& named : NAMED_FUNCTIONS) {
        if (text == named.text) {
            function = named.function;
            return true;
        }
    }
    log_warning("%s: Ignoring unknown wave function '%s'", name.c_str(), text.c_str());
    return false;
}

namespace {
constexpr std::size_t MAXIMUM_DEFORM_VERTICES_STAGES = 3;

constexpr std::int8_t MAXIMUM_TEX_UNITS = 4;

constexpr std::uint8_t MAXIMUM_TC_MOD_STAGES = 4;

constexpr std::size_t CUBE_MAP_FACE_COUNT = 6;

constexpr std::size_t FOOTSTEP_SOUND_COUNT = 4;

constexpr auto DEFAULT_HEIGHT_SCALE = 2.2f;

constexpr auto DEFAULT_PARALLAX_SCALE = 0.25f;

constexpr std::uint32_t double_sided_option = 0x4;

constexpr std::uint32_t translucent_option = 0x8;

constexpr std::uint32_t instanced_option = 0x100;

constexpr std::uint32_t reflection_masked_by_alpha_zero_option = 0x400;

constexpr std::uint16_t no_resize_texture_flag = 0x1;

constexpr std::uint16_t no_mipmap_texture_flag = 0x2;

constexpr std::uint16_t no_compress_texture_flag = 0x4;

constexpr std::uint16_t nearest_filter_texture_flag = 0x8;

constexpr std::uint16_t fix_zero_alpha_texture_flag = 0x10;

constexpr std::uint16_t fix_alpha_tested_mipmaps_texture_flag = 0x20;

constexpr std::uint16_t dx_normal_format_texture_flag = 0x80;

struct RememberedValues {
    float rotate_frequency = 0;
    float rotate_phase = 0;
    std::array<float, 3> rotate_axis = {};
    std::array<float, 3> world_position_s = {};
    std::array<float, 3> world_position_t = {};
    std::array<float, 3> vector_s = {};
    std::array<float, 3> vector_t = {};
    std::array<float, 2> scale = {};
    std::array<float, 2> scroll = {};
    std::array<float, 2> dynamic_scroll = {};
    float rotate_degrees = 0;
    std::array<float, 4> turbulence = {};
    std::array<float, 4> stretch = {};
    std::array<float, 6> transform = {};
    std::array<float, 6> object_scale = {};
    std::array<float, 6> object_offset = {};
};

struct PassState;

struct WaveParameters;

struct CubeMapFaces;

struct MaterialLoad {
    ShaderProgram& program;
    JobState& job_state;
    FilePath const& requested_path;
    std::string path_text;
    FilePath directory;
    FilePath file;
    std::string text;
    std::string destination_factor_text;
    RememberedValues remembered;

    char const* path() const {
        return path_text.c_str();
    }

    void warn(char const* format) {
        add_job_warning_formatted(job_state, format, path());
    }

    void warn_deprecated(char const* format) {
        std::string message;
        std::string requested_text;
        requested_path.get_text(requested_text);
        format_text(message, format, requested_text.c_str());
        add_job_warning_formatted(job_state, "%s", message.c_str());
    }

    void resolve_text(FilePath& result) const {
        FilePath const relative(text);
        directory.resolve_relative(relative, result);
    }

    void load_deform_vertices(XMLTagElement const* deform);
    void load_transparency(XMLTagElement const* pass, PassState& state);
    void load_options(XMLTagElement const* pass, PassState& state);
    void load_pbr_material(XMLTagElement const* workflow);
    static bool read_color(XMLTagElement const* element, Vector3<float>& color);
    bool read_wave(XMLTagElement const* element, WaveParameters& wave);
    void load_alpha_generation(XMLTagElement const* pass);
    void load_color_generation(XMLTagElement const* pass);
    CubeMapFaces read_cube_map_faces(XMLTagElement const* cube_map, std::array<FilePath*, CUBE_MAP_FACE_COUNT> const& faces);
    void load_reflection(XMLTagElement const* pass);
    void load_texture_source(XMLTagElement const* element, TexUnit& unit);
    void load_bump(XMLTagElement const* element, TexUnit& unit);
    static void load_texture_flags(XMLTagElement const* element, TexUnit& unit);
    void load_tc_gen(XMLTagElement const* element, TexUnit& unit);
    void load_tc_mod(XMLTagElement const* tc_mod, TexUnit& unit);
    void load_texture_environment(XMLTagElement const* element);
    void load_tex_units(XMLTagElement const* pass);
    void load_render_pass(XMLTagElement const* pass);
    void load_footstep_sounds(XMLTagElement const* material);
    void load_sort_order(XMLTagElement const* material);
    static void apply_bool_option(XMLTagElement const* option, char const* name, std::uint32_t& options, std::uint32_t bit);
    static void apply_bool_option(XMLTagElement const* option, char const* name, ShaderProgramOption& options, ShaderProgramOption flag);
    void load_material_options(XMLTagElement const* material);
    void load_path_tag(XMLTagElement const* material, char const* name, FilePath& path);
    bool load_material(XMLTagElement const* root);
};

float clamped_shininess(float value) {
    if (!(value > 0)) {
        return 0;
    }
    return std::fmin(value, 128.0f);
}

XMLTagElement* first_tag(XMLTagElement const* element, char const* name) {
    auto iterator = element->tag_elements(name);
    return iterator.next();
}

void reset_parameters(DeformVerticesStage& stage) {
    stage.parameters = {};
}

void MaterialLoad::load_deform_vertices(XMLTagElement const* deform) {
    auto& first = program.deform_vertices_stages[0];
    auto iterator = deform->tag_elements();
    while (auto const* element = iterator.next()) {
        auto const count = static_cast<std::uint8_t>(program.deform_vertices_stage_count);
        if (count == MAXIMUM_DEFORM_VERTICES_STAGES) {
            warn("%s: ignoring too many deformvertices stages");
            return;
        }
        auto const& name = element->name;
        if (name == "deformverticesautosprite" || name == "deformverticesautosprite2") {
            auto const second = name == "deformverticesautosprite2";
            if (count != 0) {
                warn(second ? "%s: <deformverticesautosprite2> must be first stage" : "%s: <deformverticesautosprite> must be first stage");
                continue;
            }
            reset_parameters(first);
            first.type = second ? DeformVerticesType::autosprite2 : DeformVerticesType::autosprite;
            first.wave_function = WaveFunction::sine;
            program.deform_vertices_stage_count = 1;
            continue;
        }
        if (name == "deformverticesplant") {
            if (count != 0) {
                warn("%s: <deformverticesplant> must be first stage");
                continue;
            }
            first.type = DeformVerticesType::plant;
            element->get_float_attribute("frequency", first.parameters[0]);
            auto horizontal = 0.0f;
            auto vertical = 0.0f;
            element->get_float_attribute("dx", horizontal);
            element->get_float_attribute("dy", vertical);
            first.parameters[1] = (std::fabs(horizontal) + std::fabs(vertical)) * 0.5f;
            program.deform_vertices_stage_count = static_cast<std::int8_t>(count + 1);
            continue;
        }
        if (name == "deformverticestreeittree" || name == "deformverticestreeitleaf") {
            auto const leaf = name == "deformverticestreeitleaf";
            if (count != 0) {
                warn(leaf ? "%s: <deformverticestreeitleaf> must be first stage" : "%s: <deformverticestreeittree> must be first stage");
                continue;
            }
            first.type = leaf ? DeformVerticesType::tree_it_leaf : DeformVerticesType::tree_it_tree;
            first.parameters[0] = 1000.0f;
            first.parameters[1] = 1.0f;
            element->get_float_attribute("maxdist", first.parameters[0]);
            element->get_float_attribute("intensity", first.parameters[1]);
            program.deform_vertices_stage_count = static_cast<std::int8_t>(count + 1);
            continue;
        }
        auto& stage = program.deform_vertices_stages[count];
        if (name == "deformverticesrotate") {
            element->get_float_attribute("frequency", remembered.rotate_frequency);
            element->get_float_attribute("phase", remembered.rotate_phase);
            element->get_float_attribute("rotvecx", remembered.rotate_axis[0]);
            element->get_float_attribute("rotvecy", remembered.rotate_axis[1]);
            element->get_float_attribute("rotvecz", remembered.rotate_axis[2]);
            stage.type = DeformVerticesType::rotate;
            stage.wave_function = WaveFunction::sine;
            stage.parameters = {remembered.rotate_axis[0], remembered.rotate_axis[1], remembered.rotate_axis[2], 0, remembered.rotate_phase,
                                remembered.rotate_frequency, 0};
            program.deform_vertices_stage_count = static_cast<std::int8_t>(count + 1);
            continue;
        }
        if (name == "deformverticesmove") {
            stage.type = DeformVerticesType::move;
            element->get_float_attribute("base", stage.parameters[3]);
            element->get_float_attribute("amplitude", stage.parameters[6]);
            element->get_float_attribute("phase", stage.parameters[4]);
            stage.parameters[4] = clamp_to_unit_interval(stage.parameters[4]);
            element->get_float_attribute("frequency", stage.parameters[5]);
            element->get_float_attribute("x", stage.parameters[0]);
            element->get_float_attribute("y", stage.parameters[1]);
            element->get_float_attribute("z", stage.parameters[2]);
            element->get_attribute("function", text);
            if (parse_wave_function(path_text, text, stage.wave_function)) {
                program.deform_vertices_stage_count = static_cast<std::int8_t>(count + 1);
            }
            continue;
        }
        if (name == "deformverticeswave") {
            stage.type = DeformVerticesType::wave;
            element->get_float_attribute("base", stage.parameters[3]);
            element->get_float_attribute("amplitude", stage.parameters[6]);
            element->get_float_attribute("phase", stage.parameters[4]);
            element->get_float_attribute("frequency", stage.parameters[5]);
            element->get_float_attribute("div", stage.parameters[0]);
            if (stage.parameters[0] < 0x1p-22f) {
                warn("%s: invalid 'div' in <deformverticeswave> tag\n");
                continue;
            }
            program.deform_vertices_stage_count = static_cast<std::int8_t>(count + 1);
            continue;
        }
        add_job_warning_formatted(job_state, "%s: Ignoring unknown deformvertices stage '%s'\n", path(), name.c_str());
    }
}

struct PassState {
    bool has_transparency_mode = false;
    TransparencyMode transparency_mode = TransparencyMode::opaque;
    bool alpha_test = false;
    bool premultiply_alpha = false;
    bool blend_parsed = false;
    BlendFactor source = BlendFactor::one;
    BlendFactor destination = BlendFactor::zero;
};

void MaterialLoad::load_transparency(XMLTagElement const* pass, PassState& state) {
    auto const* transparency = pass->find_tag_element("transparency");
    if (transparency == nullptr || !transparency->get_attribute("mode", text)) {
        state.has_transparency_mode = false;
        state.transparency_mode = TransparencyMode::opaque;
        return;
    }
    auto const& mode = text;
    if (mode == "opaque") {
        state.transparency_mode = TransparencyMode::opaque;
        program.set_opaque();
        state.has_transparency_mode = true;
        return;
    }
    if (mode == "cutout") {
        program.set_cutout(0.5f);
        state.has_transparency_mode = true;
        state.transparency_mode = TransparencyMode::cutout;
        return;
    }
    if (mode == "fade") {
        program.set_fade();
        state.transparency_mode = TransparencyMode::fade;
        state.has_transparency_mode = true;
        return;
    }
    if (mode == "transparency") {
        program.set_transparency();
        state.transparency_mode = TransparencyMode::transparency;
        state.has_transparency_mode = true;
        return;
    }
    if (mode == "add") {
        program.set_add();
        state.transparency_mode = TransparencyMode::add;
        state.has_transparency_mode = true;
        return;
    }
    state.has_transparency_mode = mode == "custom";
    state.transparency_mode = state.has_transparency_mode ? TransparencyMode::custom : TransparencyMode::opaque;
}

void MaterialLoad::load_options(XMLTagElement const* pass, PassState& state) {
    auto const* alpha_test = pass->find_tag_element("alphatest");
    state.alpha_test = alpha_test != nullptr && alpha_test->get_attribute("function", text) && text == "ge128";
    if (pass->has_tag_element("polygonoffset")) {
        program.options |= ShaderProgramOption::polygon_offset;
    }
    state.premultiply_alpha = pass->has_tag_element("premultiplyalpha");
    if (pass->has_tag_element("nodepthwrite")) {
        program.options |= ShaderProgramOption::no_depth_write;
    }
    if (pass->has_tag_element("linearshading")) {
        program.options |= ShaderProgramOption::linear_shading;
    }
    if (pass->has_tag_element("experimentaldoublesided")) {
        program.extended_options |= double_sided_option;
    }
    if (pass->has_tag_element("instanced")) {
        program.extended_options |= instanced_option;
    } else if (pass->has_tag_element("experimentalinstanced")) {
        warn_deprecated("%s: Deprecated experimentalinstanced, use instanced instead.");
        program.extended_options |= instanced_option;
    }
    if (pass->has_tag_element("translucenthack")) {
        program.extended_options |= translucent_option;
    } else if (pass->has_tag_element("subsurfacescatteringhack") || pass->has_tag_element("experimentalsubsurfacescattering")) {
        warn_deprecated("%s: Deprecated experimentalsubsurfacescattering, use translucenthack instead.");
        program.extended_options |= translucent_option;
    }
    auto const parse_blend_factor = [this](std::string const& factor_text, BlendFactor& factor) {
        struct NamedFactor {
            char const* text;
            BlendFactor factor;
        };
        static constexpr std::array NAMED_FACTORS = {
            NamedFactor{.text = "one", .factor = BlendFactor::one},
            NamedFactor{.text = "zero", .factor = BlendFactor::zero},
            NamedFactor{.text = "srccolor", .factor = BlendFactor::source_color},
            NamedFactor{.text = "dstcolor", .factor = BlendFactor::destination_color},
            NamedFactor{.text = "srcalpha", .factor = BlendFactor::source_alpha},
            NamedFactor{.text = "dstalpha", .factor = BlendFactor::destination_alpha},
            NamedFactor{.text = "oneminussrcalpha", .factor = BlendFactor::one_minus_source_alpha},
            NamedFactor{.text = "oneminussrccolor", .factor = BlendFactor::one_minus_source_color},
            NamedFactor{.text = "oneminusdstalpha", .factor = BlendFactor::one_minus_destination_alpha},
            NamedFactor{.text = "oneminusdstcolor", .factor = BlendFactor::one_minus_destination_color},
        };
        for (auto const& named : NAMED_FACTORS) {
            if (factor_text == named.text) {
                factor = named.factor;
                return true;
            }
        }
        log_warning("%s: Unknown blend factor '%s'", path_text.c_str(), factor_text.c_str());
        return false;
    };
    auto const* blend = pass->find_tag_element("blend");
    state.blend_parsed = blend != nullptr && blend->get_attribute("srcfactor", text) &&
                         blend->get_attribute("dstfactor", destination_factor_text) && parse_blend_factor(text, state.source) &&
                         parse_blend_factor(destination_factor_text, state.destination);
    auto const* depth_test = pass->find_tag_element("depthtest");
    if (depth_test != nullptr && depth_test->get_attribute("function", text)) {
        if (text == "lequal") {
            program.depth_function = CompareFunction::less_equal;
        } else if (text == "always") {
            program.depth_function = CompareFunction::always;
        } else if (text == "equal") {
            program.depth_function = CompareFunction::equal;
        } else if (text == "less") {
            program.depth_function = CompareFunction::less;
        } else {
            log_warning("%s: Unknown depth function '%s'", path_text.c_str(), text.c_str());
        }
    }
}

void MaterialLoad::load_pbr_material(XMLTagElement const* workflow) {
    program.options |= ShaderProgramOption::pbr_metallic_workflow;
    auto red = 1.0f;
    auto green = 1.0f;
    auto blue = 1.0f;
    double value = 0;
    if (auto const* base_color = workflow->find_tag_element("basecolor"); base_color != nullptr && base_color->get_double_attribute("r", value)) {
        red = static_cast<float>(value);
        if (base_color->get_double_attribute("g", value)) {
            green = static_cast<float>(value);
            if (base_color->get_double_attribute("b", value)) {
                blue = static_cast<float>(value);
                program.options |= ShaderProgramOption::diffuse;
            }
        }
    }
    program.diffuse_color = {.x = clamp_to_unit_interval(red), .y = clamp_to_unit_interval(green), .z = clamp_to_unit_interval(blue)};
    program.metallic = 0;
    if (workflow->get_tag_double("metallic", value)) {
        program.metallic = static_cast<float>(value);
    }
    program.metallic = clamp_to_unit_interval(program.metallic);
    program.roughness = 1;
    if (workflow->get_tag_double("roughness", value)) {
        program.roughness = static_cast<float>(value);
    }
    program.roughness = clamp_to_unit_interval(program.roughness);
}

bool MaterialLoad::read_color(XMLTagElement const* element, Vector3<float>& color) {
    double red = 0;
    double green = 0;
    double blue = 0;
    if (!element->get_double_attribute("r", red) || !element->get_double_attribute("g", green) || !element->get_double_attribute("b", blue)) {
        return false;
    }
    color = {.x = clamp_to_unit_interval(static_cast<float>(red)),
             .y = clamp_to_unit_interval(static_cast<float>(green)),
             .z = clamp_to_unit_interval(static_cast<float>(blue))};
    return true;
}

void load_custom_material(ShaderProgram& program, XMLTagElement const* material) {
    if (auto const* diffuse = material->find_tag_element("diffuse"); diffuse != nullptr && MaterialLoad::read_color(diffuse, program.diffuse_color)) {
        program.options |= ShaderProgramOption::diffuse;
    }
    if (auto const* specular = first_tag(material, "specular"); specular != nullptr && MaterialLoad::read_color(specular, program.specular_color)) {
        program.options |= ShaderProgramOption::specular;
    }
    auto const* shininess = first_tag(material, "shininess");
    double exponent = 0;
    if (shininess == nullptr || !shininess->get_double_attribute("exponent", exponent)) {
        return;
    }
    program.shininess = clamped_shininess(static_cast<float>(exponent));
    program.options |= ShaderProgramOption::shininess;
}

struct WaveParameters {
    WaveFunction function = WaveFunction::sine;
    std::array<float, 4> values = {};
};

bool MaterialLoad::read_wave(XMLTagElement const* element, WaveParameters& wave) {
    if (!element->get_attribute("function", text) || !parse_wave_function(path_text, text, wave.function)) {
        return false;
    }
    std::array<double, 4> values = {};
    if (!element->get_double_attribute("base", values[0]) || !element->get_double_attribute("amplitude", values[1]) ||
        !element->get_double_attribute("phase", values[2]) || !element->get_double_attribute("frequency", values[3])) {
        return false;
    }
    wave.values = {static_cast<float>(values[0]), static_cast<float>(values[1]), static_cast<float>(values[2]), static_cast<float>(values[3])};
    return true;
}

void MaterialLoad::load_alpha_generation(XMLTagElement const* pass) {
    auto const* generation = first_tag(pass, "alphagen");
    if (generation == nullptr || !generation->get_attribute("mode", text)) {
        return;
    }
    auto const& mode = text;
    double value = 0;
    if (mode == "const") {
        if (generation->get_double_attribute("a", value)) {
            program.set_constant_alpha(static_cast<float>(value));
        }
        return;
    }
    if (mode == "vertex") {
        program.set_alpha_from_vertex();
        return;
    }
    if (mode == "vertex_r") {
        program.set_alpha(AlphaSource::vertex_red, 1);
        return;
    }
    if (mode == "wave") {
        WaveParameters wave;
        if (read_wave(generation, wave)) {
            program.set_alpha_from_wave(wave.function, wave.values[0], wave.values[1], wave.values[2], wave.values[3]);
        }
        return;
    }
    if (mode == "depth") {
        double factor = 0;
        double offset = 0;
        if (!generation->get_double_attribute("factor", factor) || !generation->get_double_attribute("offset", offset)) {
            return;
        }
        program.alpha_parameters = {.x = static_cast<float>(factor), .y = static_cast<float>(offset), .z = 0, .w = 0};
        program.alpha_source = AlphaSource::depth;
        program.alpha_wave_function = WaveFunction::sine;
        return;
    }
    if (mode == "entity") {
        program.set_alpha(AlphaSource::entity, 1);
        return;
    }
    if (mode == "viewdotnormal") {
        if (generation->get_double_attribute("exponent", value)) {
            program.set_alpha(AlphaSource::view_dot_normal, static_cast<float>(value));
        }
        return;
    }
    if (mode == "posdotnormal" && generation->get_double_attribute("exponent", value)) {
        program.set_alpha(AlphaSource::position_dot_normal, static_cast<float>(value));
    }
}

void MaterialLoad::load_color_generation(XMLTagElement const* pass) {
    auto const* generation = first_tag(pass, "rgbgen");
    if (generation == nullptr || !generation->get_attribute("mode", text)) {
        return;
    }
    auto const& mode = text;
    if (mode == "constlighting") {
        program.set_color_from_constant_lighting();
        return;
    }
    if (mode == "lighting") {
        program.set_color_from_standard_lighting();
        return;
    }
    if (mode == "vertex") {
        program.set_color_from_vertex();
        return;
    }
    if (mode == "entity") {
        program.set_color_from_entity();
        return;
    }
    if (mode == "bumplighting") {
        program.set_color_from_bump_lighting();
        return;
    }
    if (mode == "const") {
        double red = 0;
        double green = 0;
        double blue = 0;
        if (generation->get_double_attribute("r", red) && generation->get_double_attribute("g", green) &&
            generation->get_double_attribute("b", blue)) {
            program.set_constant_color(static_cast<float>(red), static_cast<float>(green), static_cast<float>(blue));
        }
        return;
    }
    if (mode == "wave") {
        WaveParameters wave;
        if (read_wave(generation, wave)) {
            program.set_color_from_wave(wave.function, wave.values[0], wave.values[1], wave.values[2], wave.values[3]);
        }
    }
}

void load_z_feather(ShaderProgram& program, XMLTagElement const* pass) {
    auto const* feather = first_tag(pass, "zfeather");
    if (feather == nullptr) {
        return;
    }
    program.options |= ShaderProgramOption::z_feather;
    feather->get_float_attribute("fadedist", program.z_feather_fade_distance);
    auto autoscale = false;
    feather->get_bool_attribute("autoscale", autoscale);
    if (autoscale) {
        program.options |= ShaderProgramOption::z_feather_autoscale;
    }
}

struct CubeMapFaces {
    std::size_t count = 0;
    bool too_many = false;
};

CubeMapFaces MaterialLoad::read_cube_map_faces(XMLTagElement const* cube_map, std::array<FilePath*, CUBE_MAP_FACE_COUNT> const& faces) {
    auto maps = cube_map->tag_elements("map");
    for (std::size_t face = 0; face < CUBE_MAP_FACE_COUNT; ++face) {
        while (true) {
            auto const* map = maps.next();
            if (map == nullptr) {
                return {.count = face};
            }
            if (map->get_text(text)) {
                break;
            }
        }
        resolve_text(*faces[face]);
    }
    if (maps.next() != nullptr) {
        warn("%s: ignoring too many maps in <cubemap>");
        return {.count = CUBE_MAP_FACE_COUNT, .too_many = true};
    }
    return {.count = CUBE_MAP_FACE_COUNT};
}

void MaterialLoad::load_reflection(XMLTagElement const* pass) {
    auto const* reflection = first_tag(pass, "reflection");
    if (reflection == nullptr) {
        return;
    }
    auto bump = false;
    reflection->get_bool_attribute("bump", bump);
    program.options |= bump ? ShaderProgramOption::bump_reflection : ShaderProgramOption::reflection;
    auto affected_by_specular = false;
    reflection->get_bool_attribute("affectedbyspecular", affected_by_specular);
    if (affected_by_specular) {
        program.options |= ShaderProgramOption::reflection_affected_by_specular;
    }
    auto masked_by_alpha_zero = false;
    reflection->get_bool_attribute("maskedbyalphazero", masked_by_alpha_zero);
    if (masked_by_alpha_zero) {
        program.extended_options |= reflection_masked_by_alpha_zero_option;
    }
    reflection->get_float_attribute("fresnelconst", program.fresnel_constant);
    reflection->get_float_attribute("fresnelvar", program.fresnel_variable);
    auto const* cube_map = first_tag(reflection, "cubemap");
    if (cube_map == nullptr) {
        return;
    }
    auto& faces = program.reflection_cube_map_faces;
    auto const read = read_cube_map_faces(cube_map, {&faces[0], &faces[1], &faces[2], &faces[3], &faces[4], &faces[5]});
    if (read.too_many || read.count == 1 || read.count == CUBE_MAP_FACE_COUNT) {
        return;
    }
    warn("%s: ignoring invalid <cubemap>");
    for (auto& face : faces) {
        face.clear();
    }
}

void MaterialLoad::load_texture_source(XMLTagElement const* element, TexUnit& unit) {
    if (element->has_tag_element("materialtexture")) {
        unit.set_material_texture();
        return;
    }
    if (auto const* map = first_tag(element, "map"); map != nullptr) {
        if (map->get_text(text)) {
            resolve_text(file);
            unit.set_map(file);
        }
        return;
    }
    if (auto const* sprite = first_tag(element, "mapspritelod"); sprite != nullptr) {
        if (sprite->get_text(text)) {
            resolve_text(file);
            unit.set_map_sprite_lod(file);
        }
        return;
    }
    if (auto const* color_map = first_tag(element, "colormap"); color_map != nullptr) {
        auto red = 1.0f;
        auto green = 1.0f;
        auto blue = 1.0f;
        auto alpha = 1.0f;
        color_map->get_float_attribute("r", red);
        color_map->get_float_attribute("g", green);
        color_map->get_float_attribute("b", blue);
        color_map->get_float_attribute("a", alpha);
        PackedColor color;
        color.set_red_fraction(red);
        color.set_green_fraction(green);
        color.set_blue_fraction(blue);
        color.set_alpha_fraction(alpha);
        unit.set_color_map(static_cast<std::int32_t>(color.channels));
        return;
    }
    if (first_tag(element, "forwardtexcoord") != nullptr) {
        unit.set_forward_tex_coord();
        return;
    }
    if (auto const* animated = first_tag(element, "animmap"); animated != nullptr) {
        double frequency = 0;
        if (!animated->get_double_attribute("frequency", frequency)) {
            return;
        }
        std::vector<FilePath> files;
        auto maps = animated->tag_elements("map");
        while (auto const* map = maps.next()) {
            if (!map->get_text(text)) {
                continue;
            }
            files.emplace_back();
            resolve_text(files.back());
        }
        unit.set_animated_map(static_cast<float>(frequency), files);
        return;
    }
    if (auto const* cube_map = first_tag(element, "cubemap"); cube_map != nullptr) {
        std::array<FilePath, CUBE_MAP_FACE_COUNT> faces;
        auto const read = read_cube_map_faces(cube_map, {&faces[0], &faces[1], &faces[2], &faces[3], &faces[4], &faces[5]});
        if (read.count == CUBE_MAP_FACE_COUNT) {
            unit.set_cube_map_faces(faces[0], faces[1], faces[2], faces[3], faces[4], faces[5]);
        } else if (read.count == 1) {
            unit.set_cube_map_file(faces[0]);
        }
        return;
    }
    if (element->has_tag_element("waternormalmap")) {
        unit.set_water_normal_map();
        return;
    }
    if (auto const* entity = first_tag(element, "entity"); entity != nullptr) {
        std::int32_t key = 0;
        entity->get_int32_attribute("keyvalue", key);
        unit.set_entity(key);
        return;
    }
    if (element->has_tag_element("entityvideo")) {
        unit.source = TexUnitSource::entity_video;
    }
}

void MaterialLoad::load_bump(XMLTagElement const* element, TexUnit& unit) {
    auto const* bump = first_tag(element, "bump");
    if (bump == nullptr || !bump->get_attribute("mode", text)) {
        return;
    }
    auto const& mode = text;
    if (mode == "normalgloss") {
        unit.set_bump_normal_gloss();
        return;
    }
    if (mode == "heightgloss") {
        auto height = DEFAULT_HEIGHT_SCALE;
        bump->get_float_attribute("heightscale", height);
        unit.set_bump_height_gloss(height);
        return;
    }
    if (mode == "normalwithparallax") {
        auto parallax = DEFAULT_PARALLAX_SCALE;
        bump->get_float_attribute("parallaxscale", parallax);
        unit.set_bump_normal_with_parallax(parallax);
        return;
    }
    if (mode == "heightwithparallax") {
        auto height = DEFAULT_HEIGHT_SCALE;
        auto parallax = DEFAULT_PARALLAX_SCALE;
        bump->get_float_attribute("heightscale", height);
        bump->get_float_attribute("parallaxscale", parallax);
        unit.bump_mode = BumpMode::height_with_parallax;
        unit.height_scale = height;
        unit.parallax_scale = parallax;
    }
}

void MaterialLoad::load_texture_flags(XMLTagElement const* element, TexUnit& unit) {
    if (element->has_tag_element("noresize")) {
        unit.texture_flags |= no_resize_texture_flag;
    }
    if (element->has_tag_element("nomimap")) {
        unit.texture_flags |= no_mipmap_texture_flag;
    }
    if (element->has_tag_element("nocompress")) {
        unit.texture_flags |= no_compress_texture_flag;
    }
    if (element->has_tag_element("fixzeroalpha")) {
        unit.texture_flags |= fix_zero_alpha_texture_flag;
    }
    if (element->has_tag_element("fixalphatestedmipmaps")) {
        unit.texture_flags |= fix_alpha_tested_mipmaps_texture_flag;
    }
    if (element->has_tag_element("forcelineargray")) {
        unit.internal_format = TextureColorSpace::linear_gray;
    } else if (element->has_tag_element("forcelinearrgb")) {
        unit.internal_format = TextureColorSpace::linear_rgb;
    }
    if (element->has_tag_element("nearestfilter")) {
        unit.texture_flags |= nearest_filter_texture_flag;
    }
    if (element->has_tag_element("dxnormalformat")) {
        unit.texture_flags |= dx_normal_format_texture_flag;
    }
}

void remember_vector(XMLTagElement const* element, std::array<float, 3>& s, std::array<float, 3>& t) {
    element->get_float_attribute("sx", s[0]);
    element->get_float_attribute("sy", s[1]);
    element->get_float_attribute("sz", s[2]);
    element->get_float_attribute("tx", t[0]);
    element->get_float_attribute("ty", t[1]);
    element->get_float_attribute("tz", t[2]);
}

void MaterialLoad::load_tc_gen(XMLTagElement const* element, TexUnit& unit) {
    auto const* generation = first_tag(element, "tcgen");
    if (generation == nullptr || !generation->get_attribute("mode", text)) {
        return;
    }
    auto const& mode = text;
    if (mode == "base") {
        unit.set_tc_gen_base();
        return;
    }
    if (mode == "lightmapcoord") {
        unit.set_tc_gen(TcGen::lightmap_coord);
        return;
    }
    if (mode == "environment") {
        unit.set_tc_gen(TcGen::environment);
        return;
    }
    if (mode == "reflection") {
        unit.set_tc_gen(TcGen::reflection);
        return;
    }
    if (mode == "normal") {
        unit.set_tc_gen(TcGen::normal);
        return;
    }
    if (mode == "worldpos") {
        auto& s = remembered.world_position_s;
        auto& t = remembered.world_position_t;
        remember_vector(generation, s, t);
        unit.tc_gen = TcGen::world_position;
        unit.tc_gen_s = {.x = s[0], .y = s[1], .z = s[2]};
        unit.tc_gen_t = {.x = t[0], .y = t[1], .z = t[2]};
        return;
    }
    if (mode == "vector") {
        auto& s = remembered.vector_s;
        auto& t = remembered.vector_t;
        remember_vector(generation, s, t);
        unit.tc_gen = TcGen::vector;
        unit.tc_gen_s = {.x = s[0], .y = s[1], .z = s[2]};
        unit.tc_gen_t = {.x = t[0], .y = t[1], .z = t[2]};
        return;
    }
    if (mode == "colormap0") {
        unit.set_tc_gen(TcGen::color_map0);
        return;
    }
    if (mode == "colormap1") {
        unit.set_tc_gen(TcGen::color_map1);
        return;
    }
    add_job_warning_formatted(job_state, "%s: ignoring unknown tcgen '%s'\n", path(), mode.c_str());
}

void remember_six(XMLTagElement const* element, std::array<float, 6>& values) {
    element->get_float_attribute("a0", values[0]);
    element->get_float_attribute("a1", values[1]);
    element->get_float_attribute("a2", values[2]);
    element->get_float_attribute("b0", values[3]);
    element->get_float_attribute("b1", values[4]);
    element->get_float_attribute("b2", values[5]);
}

Vector3<float> first_three(std::array<float, 6> const& values) {
    return {.x = values[0], .y = values[1], .z = values[2]};
}

Vector3<float> last_three(std::array<float, 6> const& values) {
    return {.x = values[3], .y = values[4], .z = values[5]};
}

void MaterialLoad::load_tc_mod(XMLTagElement const* tc_mod, TexUnit& unit) {
    auto const& mode = text;
    if (mode == "scale") {
        tc_mod->get_float_attribute("scales", remembered.scale[0]);
        tc_mod->get_float_attribute("scalet", remembered.scale[1]);
        unit.add_tc_mod_stage()->set_scale(remembered.scale[0], remembered.scale[1]);
        return;
    }
    if (mode == "scroll") {
        tc_mod->get_float_attribute("speeds", remembered.scroll[0]);
        tc_mod->get_float_attribute("speedt", remembered.scroll[1]);
        unit.add_tc_mod_stage()->set_scroll(remembered.scroll[0], remembered.scroll[1]);
        return;
    }
    if (mode == "rotate") {
        tc_mod->get_float_attribute("degfrequency", remembered.rotate_degrees);
        unit.add_tc_mod_stage()->set_rotate(remembered.rotate_degrees);
        return;
    }
    if (mode == "dynamicscroll") {
        tc_mod->get_float_attribute("factors", remembered.dynamic_scroll[0]);
        tc_mod->get_float_attribute("factort", remembered.dynamic_scroll[1]);
        unit.add_tc_mod_stage()->set_dynamic_scroll(remembered.dynamic_scroll[0], remembered.dynamic_scroll[1]);
        return;
    }
    if (mode == "turb") {
        auto& values = remembered.turbulence;
        tc_mod->get_float_attribute("spread", values[0]);
        tc_mod->get_float_attribute("amplitude", values[1]);
        tc_mod->get_float_attribute("phase", values[2]);
        tc_mod->get_float_attribute("frequency", values[3]);
        unit.add_tc_mod_stage()->set_turbulence(values[0], values[1], values[2], values[3]);
        return;
    }
    if (mode == "stretch") {
        auto function = WaveFunction::sine;
        if (!tc_mod->get_attribute("function", text) || !parse_wave_function(path_text, text, function)) {
            return;
        }
        auto& values = remembered.stretch;
        tc_mod->get_float_attribute("base", values[0]);
        tc_mod->get_float_attribute("amplitude", values[1]);
        tc_mod->get_float_attribute("phase", values[2]);
        tc_mod->get_float_attribute("frequency", values[3]);
        unit.add_tc_mod_stage()->set_stretch(function, values[0], values[1], values[2], values[3]);
        return;
    }
    if (mode == "transform") {
        remember_six(tc_mod, remembered.transform);
        unit.add_tc_mod_stage()->set_transform(first_three(remembered.transform), last_three(remembered.transform));
        return;
    }
    if (mode == "objectscale") {
        remember_six(tc_mod, remembered.object_scale);
        unit.add_tc_mod_stage()->set_object_scale(first_three(remembered.object_scale), last_three(remembered.object_scale));
        return;
    }
    if (mode == "objectoffset") {
        remember_six(tc_mod, remembered.object_offset);
        unit.add_tc_mod_stage()->set_object_offset(first_three(remembered.object_offset), last_three(remembered.object_offset));
    }
}

void load_tc_mods(MaterialLoad& load, XMLTagElement const* element, TexUnit& unit) {
    auto tc_mods = element->tag_elements("tcmod");
    while (auto const* tc_mod = tc_mods.next()) {
        if (unit.tc_mod_stage_count == MAXIMUM_TC_MOD_STAGES) {
            load.warn("%s: ignoring too many tcmod stages");
            return;
        }
        if (!tc_mod->get_attribute("mode", load.text)) {
            continue;
        }
        load.load_tc_mod(tc_mod, unit);
    }
}

void MaterialLoad::load_texture_environment(XMLTagElement const* element) {
    auto const* environment = element->find_tag_element("texenv");
    if (environment != nullptr && environment->get_attribute("mode", text)) {
        auto const& mode = text;
        if (mode == "add") {
            warn("%s: <texenv mode=\"add\"> no longer supported");
        } else if (mode == "replace") {
            warn("%s: <texenv mode=\"replace\"> no longer supported");
        } else if (mode == "combine") {
            warn("%s: <texenv mode=\"combine\"> no longer supported");
        }
    }
    if (element->has_tag_element("constant")) {
        warn("%s: <constant> no longer supported");
    }
}

void MaterialLoad::load_tex_units(XMLTagElement const* pass) {
    auto tex_units = pass->tag_elements("texunit");
    while (auto const* element = tex_units.next()) {
        auto const index = program.tex_unit_count;
        if (index == MAXIMUM_TEX_UNITS) {
            warn("%s: ignoring too many tex units");
            return;
        }
        program.tex_unit_count = static_cast<std::int8_t>(index + 1);
        auto& unit = program.tex_units[static_cast<std::size_t>(index)];
        load_texture_source(element, unit);
        if (auto const* wrap = first_tag(element, "wrap"); wrap != nullptr && wrap->get_attribute("mode", text)) {
            if (text == "default") {
                unit.wrap_mode = WrapMode::standard;
            } else if (text == "repeat") {
                unit.wrap_mode = WrapMode::repeat;
            } else if (text == "clamp") {
                unit.wrap_mode = WrapMode::clamp;
            } else {
                log_warning("%s: Unknown wrap-mode '%s'", path_text.c_str(), text.c_str());
            }
        }
        load_bump(element, unit);
        load_texture_flags(element, unit);
        load_tc_gen(element, unit);
        load_tc_mods(*this, element, unit);
        load_texture_environment(element);
    }
}

void finish_pass(ShaderProgram& program, PassState const& state) {
    if (state.has_transparency_mode) {
        if (state.transparency_mode == TransparencyMode::custom && state.blend_parsed) {
            program.set_custom_blend(state.source, state.destination);
        }
        return;
    }
    if (state.blend_parsed) {
        auto const source = state.source;
        auto const destination = state.destination;
        if (source == BlendFactor::one && destination == BlendFactor::one) {
            program.set_add();
            program.clear_z_feather();
            return;
        }
        if (source == BlendFactor::source_alpha && destination == BlendFactor::one_minus_source_alpha) {
            program.set_fade();
            return;
        }
        if (source == BlendFactor::one && destination == BlendFactor::one_minus_source_alpha && state.premultiply_alpha) {
            program.set_transparency();
            program.clear_z_feather();
            return;
        }
        program.set_custom_blend(source, destination);
        return;
    }
    if (state.alpha_test) {
        program.set_cutout(0.5f);
        program.clear_z_feather();
        return;
    }
    program.set_opaque();
    program.clear_z_feather();
}

void MaterialLoad::load_render_pass(XMLTagElement const* pass) {
    PassState state;
    load_transparency(pass, state);
    load_options(pass, state);
    if (auto const* workflow = pass->find_tag_element("pbrmetallicworkflow"); workflow != nullptr) {
        load_pbr_material(workflow);
    } else if (auto const* material = pass->find_tag_element("custommaterial"); material != nullptr) {
        load_custom_material(program, material);
    }
    load_alpha_generation(pass);
    load_color_generation(pass);
    load_z_feather(program, pass);
    load_reflection(pass);
    load_tex_units(pass);
    if (auto const* core = pass->find_tag_element("shadercore"); core != nullptr) {
        core->get_text(program.shader_core);
        trim(program.shader_core);
    }
    finish_pass(program, state);
}

void MaterialLoad::load_footstep_sounds(XMLTagElement const* material) {
    auto const* sounds = material->find_tag_element("footstepsounds");
    if (sounds == nullptr) {
        return;
    }
    auto iterator = sounds->tag_elements("footstepsound");
    std::size_t index = 0;
    while (auto const* sound = iterator.next()) {
        if (index > FOOTSTEP_SOUND_COUNT - 1) {
            continue;
        }
        if (sound->get_text(text)) {
            resolve_text(program.footstep_sounds[index]);
        }
        ++index;
    }
    if (index == FOOTSTEP_SOUND_COUNT) {
        return;
    }
    for (auto& sound : program.footstep_sounds) {
        sound.clear();
    }
}

void MaterialLoad::load_sort_order(XMLTagElement const* material) {
    auto const* sort = material->find_tag_element("sortorder");
    if (sort == nullptr || !sort->get_text(text)) {
        return;
    }
    auto const& order = text;
    if (order == "sort") {
        program.sort_order = SortOrder::sort;
        return;
    }
    if (order == "fakewater") {
        program.sort_order = SortOrder::fake_water;
        return;
    }
    program.sort_order = order == "opaque" ? SortOrder::opaque : SortOrder::automatic;
}

void MaterialLoad::apply_bool_option(XMLTagElement const* option, char const* name, std::uint32_t& options, std::uint32_t bit) {
    auto value = false;
    if (!option->get_bool_attribute(name, value)) {
        return;
    }
    options = (options & ~(1U << bit)) | (static_cast<std::uint32_t>(value) << bit);
}

void MaterialLoad::apply_bool_option(XMLTagElement const* option, char const* name, ShaderProgramOption& options, ShaderProgramOption flag) {
    auto value = false;
    if (!option->get_bool_attribute(name, value)) {
        return;
    }
    options = with_flag(options, flag, value);
}

void MaterialLoad::load_material_options(XMLTagElement const* material) {
    auto iterator = material->tag_elements("option");
    while (auto const* option = iterator.next()) {
        apply_bool_option(option, "norender", program.options, ShaderProgramOption::no_render);
        apply_bool_option(option, "noeditorrender", program.options, ShaderProgramOption::no_editor_render);
        apply_bool_option(option, "nonsolid", program.options, ShaderProgramOption::non_solid);
        apply_bool_option(option, "shadowcastonly", program.extended_options, 0);
        apply_bool_option(option, "nofog", program.options, ShaderProgramOption::no_fog);
        apply_bool_option(option, "noshadowcast", program.options, ShaderProgramOption::no_shadow_cast);
        apply_bool_option(option, "noshadowreceive", program.options, ShaderProgramOption::no_shadow_receive);
        apply_bool_option(option, "fakewatersort", program.options, ShaderProgramOption::fake_water_sort);
        apply_bool_option(option, "alphashadow", program.options, ShaderProgramOption::alpha_shadow);
        apply_bool_option(option, "nopixelclip", program.options, ShaderProgramOption::no_pixel_clip);
        apply_bool_option(option, "topviewonly", program.options, ShaderProgramOption::top_view_only);
        apply_bool_option(option, "occluder", program.options, ShaderProgramOption::occluder);
    }
}

void MaterialLoad::load_path_tag(XMLTagElement const* material, char const* name, FilePath& path) {
    auto const* element = material->find_tag_element(name);
    if (element == nullptr || !element->get_text(text)) {
        return;
    }
    resolve_text(path);
}

bool MaterialLoad::load_material(XMLTagElement const* root) {
    auto const* material = root->find_tag_element("material");
    if (material == nullptr) {
        job_state.add_error_formatted("%s: no <material> tag found", path());
        return false;
    }
    if (auto const* description = material->find_tag_element("description"); description != nullptr) {
        description->get_text(program.description);
    }
    load_path_tag(material, "preview", program.preview);
    load_path_tag(material, "fallback", program.fallback);
    if (auto const* deform = material->find_tag_element("deformvertices"); deform != nullptr) {
        load_deform_vertices(deform);
    }
    auto passes = material->tag_elements("renderpass");
    auto first = true;
    while (auto const* pass = passes.next()) {
        if (!first) {
            warn("%s: ignoring too many render passes");
            break;
        }
        load_render_pass(pass);
        first = false;
    }
    load_footstep_sounds(material);
    load_sort_order(material);
    load_material_options(material);
    return true;
}
}

bool ShaderProgram::load(JobState& job_state, FilePath const& path) {
    MaterialLoad load{.program = *this, .job_state = job_state, .requested_path = path};
    reset();
    auto file = job_state.open_file(path, false);
    if (file == nullptr) {
        return false;
    }
    auto const& opened_path = file->path();
    file_path.assign(opened_path);
    opened_path.get_text(load.path_text);
    opened_path.get_directory(load.directory);
    XMLDocumentScope scope;
    auto error = scope.document.load(file.get());
    if (error != nullptr) {
        job_state.add_load_error(error);
        return false;
    }
    auto const* root = scope.document.root.get();
    if (root == nullptr || root->name != "root") {
        job_state.add_error_formatted("%s: no <root> tag found", load.path());
        return false;
    }
    return load.load_material(root);
}

std::unique_ptr<ShaderCore> ShaderProgram::parse_shader_core(JobState& job, FilePath const& path, bool quiet, bool physically_based) const {
    std::string text;
    auto const options = this->options;
    if (shader_core.empty()) {
        generate_default_shader_core(text);
    } else {
        text = shader_core;
    }
    ShaderParser parser;
    auto& content = job.content();
    auto const warning_flag = content.errors_as_warnings;
    content.errors_as_warnings = quiet || warning_flag;
    auto const parsed = parser.parse(&job, path, text, tex_unit_count, physically_based);
    content.errors_as_warnings = warning_flag;
    if (!parsed) {
        auto const listing_options = ListingOption{};
        auto const numbered = numbered_source(text.c_str(), &listing_options);
        job.add_error_formatted("Invalid shader core:\n%s", numbered.c_str());
    }
    auto core = parser.take_result(quiet);
    if (core) {
        core->linear = has_flag(options, ShaderProgramOption::linear_shading);
    }
    return core;
}

namespace {
constexpr std::array<char const*, 6> WAVE_NAMES = {"sine", "triangle", "square", "sawtooth", "inversesawtooth", "cosine"};

constexpr std::array<char const*, 10> BLEND_NAMES = {"zero",     "one",         "srccolor",         "dstcolor",         "srcalpha",
                                                     "dstalpha", "oneminussrcalpha", "oneminussrccolor", "oneminusdstalpha", "oneminusdstcolor"};

constexpr std::array<char const*, 4> DEPTH_NAMES = {"always", "equal", "lequal", "less"};

constexpr std::array<char const*, 3> WRAP_NAMES = {"default", "repeat", "clamp"};

constexpr std::array<char const*, 4> SORT_NAMES = {"sort", "fakewater", "sort", "opaque"};

constexpr std::uint32_t shadow_cast_only_extended_option = 0x1;

constexpr std::uint32_t translucent_extended_option = 0x8;

constexpr std::uint32_t instanced_extended_option = 0x100;

constexpr std::uint32_t reflection_masked_extended_option = 0x400;

constexpr float COLOR_CHANNEL_MAXIMUM = 255.0f;

struct Writer {
    ShaderProgram& program;
    JobState& job;
    FilePath directory;
    FilePath relative;

    char const* wave_name(WaveFunction function) {
        auto const index = static_cast<std::uint8_t>(function);
        if (index < WAVE_NAMES.size()) {
            return WAVE_NAMES[index];
        }
        job.add_error_formatted("Internal Error: unknown wave function: %d", static_cast<int>(index));
        return "sine";
    }

    char const* blend_name(BlendFactor factor) {
        auto const index = static_cast<std::uint8_t>(factor);
        if (index < BLEND_NAMES.size()) {
            return BLEND_NAMES[index];
        }
        job.add_error_formatted("Internal Error: unknown blend factor: %d", static_cast<int>(index));
        return "zero";
    }

    void add_relative_text(XMLTagElement* tag, FilePath const& path) {
        directory.relative_path_to(path, relative, false);
        tag->add_text(relative.text);
    }

    void add_color(XMLTagElement* tag, float red, float green, float blue) {
        tag->add_double_attribute("r", red);
        tag->add_double_attribute("g", green);
        tag->add_double_attribute("b", blue);
    }

    void write_deform_vertices(XMLTagElement* material) {
        auto* const deform = material->add_tag_element("deformvertices");
        for (std::int64_t index = 0; index < program.deform_vertices_stage_count; ++index) {
            auto const& stage = program.deform_vertices_stages[static_cast<std::size_t>(index)];
            auto const& p = stage.parameters;
            switch (stage.type) {
            case DeformVerticesType::wave: {
                auto* const tag = deform->add_tag_element("deformverticeswave");
                tag->add_double_attribute("base", p[3]);
                tag->add_double_attribute("amplitude", p[6]);
                tag->add_double_attribute("phase", p[4]);
                tag->add_double_attribute("frequency", p[5]);
                tag->add_double_attribute("div", p[0]);
                break;
            }
            case DeformVerticesType::move: {
                auto* const tag = deform->add_tag_element("deformverticesmove");
                tag->add_double_attribute("base", p[3]);
                tag->add_double_attribute("amplitude", p[6]);
                tag->add_double_attribute("phase", p[4]);
                tag->add_double_attribute("frequency", p[5]);
                tag->add_double_attribute("x", p[0]);
                tag->add_double_attribute("y", p[1]);
                tag->add_double_attribute("z", p[2]);
                tag->add_attribute_text("function", wave_name(stage.wave_function));
                break;
            }
            case DeformVerticesType::autosprite:
                deform->add_tag_element("deformverticesautosprite");
                break;
            case DeformVerticesType::autosprite2:
                deform->add_tag_element("deformverticesautosprite2");
                break;
            case DeformVerticesType::rotate: {
                auto* const tag = deform->add_tag_element("deformverticesrotate");
                tag->add_double_attribute("frequency", p[5]);
                tag->add_double_attribute("phase", p[4]);
                tag->add_double_attribute("rotvecx", p[0]);
                tag->add_double_attribute("rotvecy", p[1]);
                tag->add_double_attribute("rotvecz", p[2]);
                break;
            }
            case DeformVerticesType::plant: {
                auto* const tag = deform->add_tag_element("deformverticesplant");
                tag->add_double_attribute("frequency", p[0]);
                tag->add_double_attribute("dx", p[1]);
                tag->add_double_attribute("dy", p[1]);
                break;
            }
            case DeformVerticesType::tree_it_tree: {
                auto* const tag = deform->add_tag_element("deformverticestreeittree");
                tag->add_double_attribute("maxdist", p[0]);
                tag->add_double_attribute("intensity", p[1]);
                break;
            }
            case DeformVerticesType::tree_it_leaf: {
                auto* const tag = deform->add_tag_element("deformverticestreeitleaf");
                tag->add_double_attribute("maxdist", p[0]);
                tag->add_double_attribute("intensity", p[1]);
                break;
            }
            default:
                break;
            }
        }
    }

    void write_transparency(XMLTagElement* pass) {
        switch (program.transparency_mode) {
        case TransparencyMode::cutout: {
            pass->add_tag_element("transparency")->add_attribute_text("mode", "cutout");
            pass->add_tag_element("alphatest")->add_attribute_text("function", "ge128");
            break;
        }
        case TransparencyMode::transparency: {
            pass->add_tag_element("transparency")->add_attribute_text("mode", "transparency");
            pass->add_tag_element("premultiplyalpha");
            auto* const blend = pass->add_tag_element("blend");
            blend->add_attribute_text("srcfactor", "one");
            blend->add_attribute_text("dstfactor", "oneminussrcalpha");
            break;
        }
        case TransparencyMode::fade: {
            pass->add_tag_element("transparency")->add_attribute_text("mode", "fade");
            auto* const blend = pass->add_tag_element("blend");
            blend->add_attribute_text("srcfactor", "srcalpha");
            blend->add_attribute_text("dstfactor", "oneminussrcalpha");
            break;
        }
        case TransparencyMode::add: {
            pass->add_tag_element("transparency")->add_attribute_text("mode", "add");
            auto* const blend = pass->add_tag_element("blend");
            blend->add_attribute_text("srcfactor", "one");
            blend->add_attribute_text("dstfactor", "one");
            break;
        }
        case TransparencyMode::custom: {
            pass->add_tag_element("transparency")->add_attribute_text("mode", "custom");
            auto* const blend = pass->add_tag_element("blend");
            blend->add_attribute_text("srcfactor", blend_name(program.source_blend_factor));
            blend->add_attribute_text("dstfactor", blend_name(program.destination_blend_factor));
            break;
        }
        default:
            pass->add_tag_element("transparency")->add_attribute_text("mode", "opaque");
            break;
        }
    }

    void write_pass_flags(XMLTagElement* pass) {
        if (has_flag(program.options, ShaderProgramOption::polygon_offset)) {
            pass->add_tag_element("polygonoffset");
        }
        if (has_flag(program.options, ShaderProgramOption::no_depth_write)) {
            pass->add_tag_element("nodepthwrite");
        }
        if (has_flag(program.options, ShaderProgramOption::linear_shading)) {
            pass->add_tag_element("linearshading");
        }
        if ((program.extended_options & instanced_extended_option) != 0) {
            pass->add_tag_element("instanced");
        }
        if ((program.extended_options & translucent_extended_option) != 0) {
            pass->add_tag_element("translucenthack");
        }
        if (program.depth_function != CompareFunction::less_equal) {
            auto* const depth = pass->add_tag_element("depthtest");
            auto const index = static_cast<std::uint8_t>(program.depth_function);
            char const* name = "lequal";
            if (index < DEPTH_NAMES.size()) {
                name = DEPTH_NAMES[index];
            } else {
                job.add_error_formatted("Internal Error: unknown depth function: %d", static_cast<int>(index));
            }
            depth->add_attribute_text("function", name);
        }
    }

    void write_material_model(XMLTagElement* pass) {
        if (has_flag(program.options, ShaderProgramOption::pbr_metallic_workflow)) {
            auto* const pbr = pass->add_tag_element("pbrmetallicworkflow");
            if (has_flag(program.options, ShaderProgramOption::diffuse)) {
                auto* const base = pbr->add_tag_element("basecolor");
                add_color(base, program.diffuse_color.x, program.diffuse_color.y, program.diffuse_color.z);
            }
            pbr->add_tag_with_double("metallic", program.metallic);
            pbr->add_tag_with_double("roughness", program.roughness);
        } else if (has_flag(program.options, ShaderProgramOption::custom_material)) {
            auto* const custom = pass->add_tag_element("custommaterial");
            if (has_flag(program.options, ShaderProgramOption::diffuse)) {
                auto* const diffuse = custom->add_tag_element("diffuse");
                add_color(diffuse, program.diffuse_color.x, program.diffuse_color.y, program.diffuse_color.z);
                auto* const ambient = custom->add_tag_element("ambient");
                add_color(ambient, program.diffuse_color.x, program.diffuse_color.y, program.diffuse_color.z);
            }
            if (has_flag(program.options, ShaderProgramOption::specular)) {
                auto* const specular = custom->add_tag_element("specular");
                add_color(specular, program.specular_color.x, program.specular_color.y, program.specular_color.z);
            }
            if (has_flag(program.options, ShaderProgramOption::shininess)) {
                custom->add_tag_element("shininess")->add_double_attribute("exponent", program.shininess);
            }
        }
        if (has_flag(program.options, ShaderProgramOption::z_feather)) {
            auto* const feather = pass->add_tag_element("zfeather");
            feather->add_double_attribute("fadedist", program.z_feather_fade_distance);
            feather->add_bool_attribute("autoscale", has_flag(program.options, ShaderProgramOption::z_feather_autoscale));
        }
    }

    void write_reflection(XMLTagElement* pass) {
        if (!has_flag(program.options, ShaderProgramOption::any_reflection)) {
            return;
        }
        auto* const reflection = pass->add_tag_element("reflection");
        if (has_flag(program.options, ShaderProgramOption::bump_reflection)) {
            reflection->add_bool_attribute("bump", true);
        }
        if (has_flag(program.options, ShaderProgramOption::reflection_affected_by_specular)) {
            reflection->add_bool_attribute("affectedbyspecular", true);
        }
        if ((program.extended_options & reflection_masked_extended_option) != 0) {
            reflection->add_bool_attribute("maskedbyalphazero", true);
        }
        reflection->add_double_attribute("fresnelconst", program.fresnel_constant);
        reflection->add_double_attribute("fresnelvar", program.fresnel_variable);
        auto const& faces = program.reflection_cube_map_faces;
        if (faces[0].text.empty()) {
            return;
        }
        auto* const cube_map = reflection->add_tag_element("cubemap");
        for (auto const& face : faces) {
            if (face.text.empty()) {
                return;
            }
            add_relative_text(cube_map->add_tag_element("map"), face);
        }
    }

    void write_alpha_generation(XMLTagElement* pass) {
        auto const& a = program.alpha_parameters;
        switch (program.alpha_source) {
        case AlphaSource::constant: {
            if (a.x == 1.0f) {
                return;
            }
            auto* const tag = pass->add_tag_element("alphagen");
            tag->add_attribute_text("mode", "const");
            tag->add_double_attribute("a", a.x);
            return;
        }
        case AlphaSource::wave: {
            auto* const tag = pass->add_tag_element("alphagen");
            tag->add_attribute_text("mode", "wave");
            tag->add_attribute_text("function", wave_name(program.alpha_wave_function));
            tag->add_double_attribute("base", a.x);
            tag->add_double_attribute("amplitude", a.y);
            tag->add_double_attribute("phase", a.z);
            tag->add_double_attribute("frequency", a.w);
            return;
        }
        case AlphaSource::vertex:
            pass->add_tag_element("alphagen")->add_attribute_text("mode", "vertex");
            return;
        case AlphaSource::depth: {
            auto* const tag = pass->add_tag_element("alphagen");
            tag->add_attribute_text("mode", "depth");
            tag->add_double_attribute("factor", a.x);
            tag->add_double_attribute("offset", a.y);
            return;
        }
        case AlphaSource::view_dot_normal: {
            auto* const tag = pass->add_tag_element("alphagen");
            tag->add_attribute_text("mode", "viewdotnormal");
            tag->add_double_attribute("exponent", a.x);
            return;
        }
        case AlphaSource::position_dot_normal: {
            auto* const tag = pass->add_tag_element("alphagen");
            tag->add_attribute_text("mode", "posdotnormal");
            tag->add_double_attribute("exponent", a.x);
            return;
        }
        case AlphaSource::entity:
            pass->add_tag_element("alphagen")->add_attribute_text("mode", "entity");
            return;
        case AlphaSource::vertex_red:
            pass->add_tag_element("alphagen")->add_attribute_text("mode", "vertex_r");
            return;
        default:
            return;
        }
    }

    void write_color_generation(XMLTagElement* pass) {
        auto const& c = program.color_parameters;
        switch (program.color_source) {
        case ColorSource::constant: {
            if (c.x == 1.0f && c.y == 1.0f && c.z == 1.0f) {
                return;
            }
            auto* const tag = pass->add_tag_element("rgbgen");
            tag->add_attribute_text("mode", "const");
            tag->add_double_attribute("r", c.x);
            tag->add_double_attribute("g", c.y);
            tag->add_double_attribute("b", c.z);
            return;
        }
        case ColorSource::constant_lighting:
            pass->add_tag_element("rgbgen")->add_attribute_text("mode", "constlighting");
            return;
        case ColorSource::standard_lighting:
            pass->add_tag_element("rgbgen")->add_attribute_text("mode", "lighting");
            return;
        case ColorSource::bump_lighting:
            pass->add_tag_element("rgbgen")->add_attribute_text("mode", "bumplighting");
            return;
        case ColorSource::wave: {
            auto* const tag = pass->add_tag_element("rgbgen");
            tag->add_attribute_text("mode", "wave");
            tag->add_attribute_text("function", wave_name(program.color_wave_function));
            tag->add_double_attribute("base", c.x);
            tag->add_double_attribute("amplitude", c.y);
            tag->add_double_attribute("phase", c.z);
            tag->add_double_attribute("frequency", c.w);
            return;
        }
        case ColorSource::vertex:
            pass->add_tag_element("rgbgen")->add_attribute_text("mode", "vertex");
            return;
        case ColorSource::entity:
            pass->add_tag_element("rgbgen")->add_attribute_text("mode", "entity");
            return;
        default:
            return;
        }
    }

    bool single_map_path(TexUnit const& unit) {
        if (unit.files.size() != 1) {
            job.add_error("Invalid number of texture files");
            return false;
        }
        if (unit.files[0].text.empty()) {
            job.add_error("Empty texture file path");
            return false;
        }
        return true;
    }

    void write_tex_unit_source(XMLTagElement* tag, TexUnit const& unit) {
        switch (unit.source) {
        case TexUnitSource::material_texture:
            tag->add_tag_element("materialtexture");
            return;
        case TexUnitSource::map:
            if (single_map_path(unit)) {
                add_relative_text(tag->add_tag_element("map"), unit.files[0]);
            }
            return;
        case TexUnitSource::map_sprite_lod:
            if (single_map_path(unit)) {
                add_relative_text(tag->add_tag_element("mapspritelod"), unit.files[0]);
            }
            return;
        case TexUnitSource::animated_map: {
            if (unit.files.empty()) {
                job.add_error("Invalid number of animation texture files");
                return;
            }
            for (auto const& file : unit.files) {
                if (file.text.empty()) {
                    job.add_error("Empty animation texture file path");
                    return;
                }
            }
            auto* const animation = tag->add_tag_element("animmap");
            animation->add_double_attribute("frequency", unit.animation_frequency);
            for (auto const& file : unit.files) {
                add_relative_text(animation->add_tag_element("map"), file);
            }
            return;
        }
        case TexUnitSource::color_map: {
            auto* const color_map = tag->add_tag_element("colormap");
            auto const color = static_cast<std::uint32_t>(unit.source_value);
            auto const red = static_cast<float>(color & 0xff) / COLOR_CHANNEL_MAXIMUM;
            color_map->add_double_attribute("r", red);
            auto const green = static_cast<float>((color >> 8) & 0xff) / COLOR_CHANNEL_MAXIMUM;
            color_map->add_double_attribute("g", green);
            auto const blue = static_cast<float>((color >> 16) & 0xff) / COLOR_CHANNEL_MAXIMUM;
            color_map->add_double_attribute("b", blue);
            auto const alpha = static_cast<float>(color >> 24) / COLOR_CHANNEL_MAXIMUM;
            color_map->add_double_attribute("a", alpha);
            return;
        }
        case TexUnitSource::forward_tex_coord:
            tag->add_tag_element("forwardtexcoord");
            return;
        case TexUnitSource::cube_map: {
            auto const count = unit.files.size();
            if (count != 1 && count != 6) {
                job.add_error("Invalid number of cubemap texture files");
                return;
            }
            for (auto const& file : unit.files) {
                if (file.text.empty()) {
                    job.add_error("Empty cubemap texture file path");
                    return;
                }
            }
            auto* const cube_map = tag->add_tag_element("cubemap");
            for (auto const& file : unit.files) {
                add_relative_text(cube_map->add_tag_element("map"), file);
            }
            return;
        }
        case TexUnitSource::water_normal_map:
            tag->add_tag_element("waternormalmap");
            return;
        case TexUnitSource::entity_video:
            tag->add_tag_element("entityvideo");
            return;
        case TexUnitSource::entity: {
            auto* const entity = tag->add_tag_element("entity");
            if (unit.source_value != 0) {
                entity->add_int32_attribute("keyvalue", unit.source_value);
            }
            return;
        }
        default:
            return;
        }
    }

    void write_tex_unit_wrap_and_bump(XMLTagElement* tag, TexUnit const& unit) {
        if (unit.wrap_mode != WrapMode::standard) {
            auto* const wrap = tag->add_tag_element("wrap");
            auto const index = static_cast<std::uint8_t>(unit.wrap_mode);
            char const* name = "default";
            if (index < WRAP_NAMES.size()) {
                name = WRAP_NAMES[index];
            } else {
                job.add_error_formatted("Internal Error: unknown wrap mode: %d", static_cast<int>(index));
            }
            wrap->add_attribute_text("mode", name);
        }
        switch (unit.bump_mode) {
        case BumpMode::normal_gloss:
            tag->add_tag_element("bump")->add_attribute_text("mode", "normalgloss");
            break;
        case BumpMode::height_gloss: {
            auto* const bump = tag->add_tag_element("bump");
            bump->add_attribute_text("mode", "heightgloss");
            bump->add_double_attribute("heightscale", unit.height_scale);
            break;
        }
        case BumpMode::normal_with_parallax: {
            auto* const bump = tag->add_tag_element("bump");
            bump->add_attribute_text("mode", "normalwithparallax");
            bump->add_double_attribute("parallaxscale", unit.parallax_scale);
            break;
        }
        case BumpMode::height_with_parallax: {
            auto* const bump = tag->add_tag_element("bump");
            bump->add_attribute_text("mode", "heightwithparallax");
            bump->add_double_attribute("heightscale", unit.height_scale);
            bump->add_double_attribute("parallaxscale", unit.parallax_scale);
            break;
        }
        default:
            break;
        }
    }

    void write_tex_unit_flags(XMLTagElement* tag, TexUnit const& unit) {
        if ((unit.texture_flags & 0x1) != 0) {
            tag->add_tag_element("noresize");
        }
        if ((unit.texture_flags & 0x2) != 0) {
            tag->add_tag_element("nomimap");
        }
        if ((unit.texture_flags & 0x4) != 0) {
            tag->add_tag_element("nocompress");
        }
        if ((unit.texture_flags & 0x10) != 0) {
            tag->add_tag_element("fixzeroalpha");
        }
        if ((unit.texture_flags & 0x20) != 0) {
            tag->add_tag_element("fixalphatestedmipmaps");
        }
        if (unit.internal_format == TextureColorSpace::linear_gray) {
            tag->add_tag_element("forcelineargray");
        } else if (unit.internal_format == TextureColorSpace::linear_rgb) {
            tag->add_tag_element("forcelinearrgb");
        }
        if ((unit.texture_flags & 0x8) != 0) {
            tag->add_tag_element("nearestfilter");
        }
        if ((unit.texture_flags & 0x80) != 0) {
            tag->add_tag_element("dxnormalformat");
        }
    }

    void write_tc_gen_vectors(XMLTagElement* gen, TexUnit const& unit) {
        gen->add_double_attribute("sx", unit.tc_gen_s.x);
        gen->add_double_attribute("sy", unit.tc_gen_s.y);
        gen->add_double_attribute("sz", unit.tc_gen_s.z);
        gen->add_double_attribute("tx", unit.tc_gen_t.x);
        gen->add_double_attribute("ty", unit.tc_gen_t.y);
        gen->add_double_attribute("tz", unit.tc_gen_t.z);
    }

    void write_tc_gen(XMLTagElement* tag, TexUnit const& unit) {
        switch (unit.tc_gen) {
        case TcGen::base:
            tag->add_tag_element("tcgen")->add_attribute_text("mode", "base");
            break;
        case TcGen::lightmap_coord:
            tag->add_tag_element("tcgen")->add_attribute_text("mode", "lightmapcoord");
            break;
        case TcGen::vector: {
            auto* const gen = tag->add_tag_element("tcgen");
            gen->add_attribute_text("mode", "vector");
            write_tc_gen_vectors(gen, unit);
            break;
        }
        case TcGen::environment:
            tag->add_tag_element("tcgen")->add_attribute_text("mode", "environment");
            break;
        case TcGen::reflection:
            tag->add_tag_element("tcgen")->add_attribute_text("mode", "reflection");
            break;
        case TcGen::normal:
            tag->add_tag_element("tcgen")->add_attribute_text("mode", "normal");
            break;
        case TcGen::world_position: {
            auto* const gen = tag->add_tag_element("tcgen");
            gen->add_attribute_text("mode", "worldpos");
            write_tc_gen_vectors(gen, unit);
            break;
        }
        case TcGen::color_map0:
            tag->add_tag_element("tcgen")->add_attribute_text("mode", "colormap0");
            break;
        case TcGen::color_map1:
            tag->add_tag_element("tcgen")->add_attribute_text("mode", "colormap1");
            break;
        default:
            break;
        }
    }

    void write_six_parameters(XMLTagElement* tag, TcModStage const& stage) {
        auto const& p = stage.parameters;
        tag->add_double_attribute("a0", p[0]);
        tag->add_double_attribute("a1", p[1]);
        tag->add_double_attribute("a2", p[2]);
        tag->add_double_attribute("b0", p[3]);
        tag->add_double_attribute("b1", p[4]);
        tag->add_double_attribute("b2", p[5]);
    }

    void write_tc_mod(XMLTagElement* unit_tag, TcModStage const& stage) {
        auto const& p = stage.parameters;
        switch (stage.type) {
        case TcModType::rotate: {
            auto* const tag = unit_tag->add_tag_element("tcmod");
            tag->add_attribute_text("mode", "rotate");
            tag->add_double_attribute("degfrequency", p[0]);
            break;
        }
        case TcModType::scale: {
            auto* const tag = unit_tag->add_tag_element("tcmod");
            tag->add_attribute_text("mode", "scale");
            tag->add_double_attribute("scales", p[0]);
            tag->add_double_attribute("scalet", p[1]);
            break;
        }
        case TcModType::scroll: {
            auto* const tag = unit_tag->add_tag_element("tcmod");
            tag->add_attribute_text("mode", "scroll");
            tag->add_double_attribute("speeds", p[0]);
            tag->add_double_attribute("speedt", p[1]);
            break;
        }
        case TcModType::stretch: {
            auto* const tag = unit_tag->add_tag_element("tcmod");
            tag->add_attribute_text("mode", "stretch");
            tag->add_attribute_text("function", wave_name(stage.wave_function));
            tag->add_double_attribute("base", p[0]);
            tag->add_double_attribute("amplitude", p[1]);
            tag->add_double_attribute("phase", p[2]);
            tag->add_double_attribute("frequency", p[3]);
            break;
        }
        case TcModType::transform: {
            auto* const tag = unit_tag->add_tag_element("tcmod");
            tag->add_attribute_text("mode", "transform");
            write_six_parameters(tag, stage);
            break;
        }
        case TcModType::turbulence: {
            auto* const tag = unit_tag->add_tag_element("tcmod");
            tag->add_attribute_text("mode", "turb");
            tag->add_double_attribute("spread", p[0]);
            tag->add_double_attribute("amplitude", p[1]);
            tag->add_double_attribute("phase", p[2]);
            tag->add_double_attribute("frequency", p[3]);
            break;
        }
        case TcModType::dynamic_scroll: {
            auto* const tag = unit_tag->add_tag_element("tcmod");
            tag->add_attribute_text("mode", "dynamicscroll");
            tag->add_double_attribute("factors", p[0]);
            tag->add_double_attribute("factort", p[1]);
            break;
        }
        case TcModType::object_scale: {
            auto* const tag = unit_tag->add_tag_element("tcmod");
            tag->add_attribute_text("mode", "objectscale");
            write_six_parameters(tag, stage);
            break;
        }
        case TcModType::object_offset: {
            auto* const tag = unit_tag->add_tag_element("tcmod");
            tag->add_attribute_text("mode", "objectoffset");
            write_six_parameters(tag, stage);
            break;
        }
        default:
            break;
        }
    }

    void write_tex_units(XMLTagElement* pass) {
        for (std::int64_t index = 0; index < program.tex_unit_count; ++index) {
            auto const& unit = program.tex_units[static_cast<std::size_t>(index)];
            auto* const tag = pass->add_tag_element("texunit");
            write_tex_unit_source(tag, unit);
            write_tex_unit_wrap_and_bump(tag, unit);
            write_tex_unit_flags(tag, unit);
            write_tc_gen(tag, unit);
            for (std::size_t stage = 0; stage < unit.tc_mod_stage_count; ++stage) {
                write_tc_mod(tag, unit.tc_mod_stages[stage]);
            }
        }
    }

    void write_option(XMLTagElement* material, char const* name) {
        material->add_tag_element("option")->add_bool_attribute(name, true);
    }

    void warn_about_option_combinations() {
        if (has_flag(program.options, ShaderProgramOption::no_render) && has_flag(program.options, ShaderProgramOption::no_editor_render)) {
            log_warning(
                "The 'No Render' and 'No Editor Render' options are used together. This makes no sense, because the material will not be renderer at all. "
                "Instead you should delete the polygons in the 3d model.\n");
        }
        if (has_flag(program.options, ShaderProgramOption::top_view_only) && has_flag(program.options, ShaderProgramOption::no_editor_render)) {
            log_warning(
                "The 'Top View Only' and 'No Editor Render' options are used together. This makes no sense, because the material will never be rendered in "
                "editor.\n");
        }
        if ((program.extended_options & shadow_cast_only_extended_option) != 0 && has_flag(program.options, ShaderProgramOption::no_shadow_cast)) {
            log_warning(
                "The 'No Render (Shadow cast only)' and 'No Shadow Cast' options are used together. This makes no sense because the material will never be "
                "rendered at all. Consider using the other 'No Render' options instead.\n");
        }
    }

    void write_options(XMLTagElement* material) {
        auto const options = [this](ShaderProgramOption flag) { return has_flag(program.options, flag); };
        if (options(ShaderProgramOption::no_render)) {
            write_option(material, "norender");
        }
        if (options(ShaderProgramOption::no_editor_render)) {
            write_option(material, "noeditorrender");
        }
        if ((program.extended_options & shadow_cast_only_extended_option) != 0) {
            write_option(material, "shadowcastonly");
        }
        if (options(ShaderProgramOption::non_solid)) {
            write_option(material, "nonsolid");
        }
        if (options(ShaderProgramOption::no_fog)) {
            write_option(material, "nofog");
        }
        if (options(ShaderProgramOption::no_shadow_cast)) {
            write_option(material, "noshadowcast");
        }
        if (options(ShaderProgramOption::no_shadow_receive)) {
            write_option(material, "noshadowreceive");
        }
        if (options(ShaderProgramOption::fake_water_sort)) {
            write_option(material, "fakewatersort");
        }
        if (options(ShaderProgramOption::alpha_shadow)) {
            write_option(material, "alphashadow");
        }
        if (options(ShaderProgramOption::no_pixel_clip)) {
            write_option(material, "nopixelclip");
        }
        if (options(ShaderProgramOption::top_view_only)) {
            write_option(material, "topviewonly");
        }
        if (options(ShaderProgramOption::occluder)) {
            write_option(material, "occluder");
        }
    }

    void write_footstep_sounds(XMLTagElement* material) {
        auto const& sounds = program.footstep_sounds;
        for (auto const& sound : sounds) {
            if (sound.text.empty()) {
                return;
            }
        }
        auto* const tag = material->add_tag_element("footstepsounds");
        for (auto const& sound : sounds) {
            if (sound.text.empty()) {
                continue;
            }
            directory.relative_path_to(sound, relative, false);
            tag->add_tag_element("footstepsound")->add_text(relative.text);
        }
    }

    void write_sort_order(XMLTagElement* material) {
        if (program.sort_order == SortOrder::automatic) {
            return;
        }
        auto* const tag = material->add_tag_element("sortorder");
        char const* name = "auto";
        if (static_cast<std::size_t>(program.sort_order) < SORT_NAMES.size()) {
            name = SORT_NAMES[static_cast<std::size_t>(program.sort_order)];
        }
        tag->add_text_characters(name);
    }

    void write_material(XMLTagElement* material) {
        if (!program.description.empty()) {
            material->add_tag_element("description")->add_text(program.description);
        }
        if (!program.preview.text.empty()) {
            directory.relative_path_to(program.preview, relative, false);
            material->add_tag_element("preview")->add_text(relative.text);
        }
        if (!program.fallback.text.empty()) {
            directory.relative_path_to(program.fallback, relative, false);
            material->add_tag_element("fallback")->add_text(relative.text);
        }
        if (program.deform_vertices_stage_count >= 1) {
            write_deform_vertices(material);
        }
        auto* const pass = material->add_tag_element("renderpass");
        if (!program.shader_core.empty()) {
            pass->add_tag_element("shadercore")->add_text(program.shader_core);
        }
        write_transparency(pass);
        write_pass_flags(pass);
        write_material_model(pass);
        write_reflection(pass);
        write_alpha_generation(pass);
        write_color_generation(pass);
        write_tex_units(pass);
        warn_about_option_combinations();
        write_options(material);
        write_footstep_sounds(material);
        write_sort_order(material);
    }
};
}

bool ShaderProgram::save(JobState& job_state, FilePath const& path) {
    auto file = open_normal_file(path);
    if (file == nullptr) {
        return false;
    }
    Writer writer{.program = *this, .job = job_state};
    XMLDocument document;
    document.latin1 = false;
    path.get_directory(writer.directory);
    auto* const root = document.create_root("root");
    auto* const material = root->add_tag_element("material");
    writer.write_material(material);
    document.format("  ");
    auto error = document.save(file.get());
    auto const saved = error == nullptr;
    if (!saved) {
        job_state.add_error_object("Cannot save scene object", error);
        error.reset();
    }
    return saved;
}
}
