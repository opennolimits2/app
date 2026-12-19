#include "engine/frame_render_helper.hpp"

#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/csv_helper.hpp"
#include "engine/engine.hpp"
#include "engine/engine_option.hpp"
#include "engine/engine_textures.hpp"
#include "engine/env_param.hpp"
#include "engine/environment_state.hpp"
#include "engine/file_path.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/locale_scope.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/material_shader.hpp"
#include "engine/render_options.hpp"
#include "engine/render_pass.hpp"
#include "engine/render_pass_creation.hpp"
#include "engine/render_program_env_params.hpp"
#include "engine/render_program_environment.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_shader_conversion.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shader_core.hpp"
#include "engine/shader_defines.hpp"
#include "engine/shader_program.hpp"
#include "engine/shared_resource.hpp"
#include "engine/text_format.hpp"
#include "engine/texture.hpp"
#include "engine/texture_binding.hpp"
#include "engine/universal_render_program.hpp"
#include "engine/vertex_attribute_arrays.hpp"
#include "engine/vertex_format.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr std::uint32_t MAXIMUM_BONES_PER_RENDER_LIST = 0x40;
constexpr float MINIMUM_DIVISOR = 0x1.0p-22f;
constexpr std::uint32_t REALTIME_SHADOWS = 2;
constexpr std::uint32_t SAMPLER_COUNT = 8;
constexpr std::int32_t NO_SAMPLER = -1;
constexpr std::int32_t RANDOM_NOISE_SAMPLER = 13;
constexpr std::int32_t BRDF_LOOKUP_SAMPLER = 12;
constexpr std::int32_t GLOBAL_REFLECTION_SAMPLER = 11;
constexpr std::int32_t VERTEX_ATTRIBUTE_SLOTS = 16;
constexpr std::size_t DIFFUSE_LIGHT_PARAMETER = 0;
constexpr std::size_t SPECULAR_LIGHT_PARAMETER = 3;
constexpr std::size_t SHININESS_LIGHT_PARAMETER = 6;
constexpr std::int32_t INSTANCED_DRAW_ATTRIBUTES = 6;

enum class LightingMode : std::uint8_t {
    none = 0,
    bump_black = 1,
    bump_with_shadows = 2,
    bump_without_shadows = 3,
    bump_additional_point_spot = 4,
    bump_additional_spot_shadow = 5,
    bump_additional_spot_cookie = 6,
    bump_additional_spot_shadow_cookie = 7,
    bump_deferred = 8,
    basic_black = 9,
    basic_with_shadows = 10,
    basic_without_shadows = 11,
    basic_additional_point_spot = 12,
    basic_additional_spot_shadow = 13,
    basic_additional_spot_cookie = 14,
    basic_additional_spot_shadow_cookie = 15,
    basic_deferred = 16,
    constant_black = 17,
    constant_with_shadows = 18,
    constant_without_shadows = 19,
    constant_additional_point_spot = 20,
    constant_additional_spot_shadow = 21,
    constant_additional_spot_cookie = 22,
    constant_additional_spot_shadow_cookie = 23,
    constant_deferred = 24,
};

enum class MotionVectorMode : std::uint32_t {
    standard,
    computed,
    suppressed,
};

enum class PassStoreKind : std::uint32_t {
    screen = 0x0,
    forward = 0x1,
    depth = 0x2,
    shadow_map = 0x3,
    deferred = 0x4,
    post_fx = 0x5,
    diffuse_decal = 0x6,
    refraction_mark = 0xe,
};

struct TransparencyBlend {
    bool blended = false;
    BlendFactor source_factor = BlendFactor::one;
    BlendFactor destination_factor = BlendFactor::zero;
};

struct PassAcceptance {
    bool accepted = false;
    bool blended = false;
    bool depth_only = false;
    bool additive_light = false;
    BlendFactor source_factor = BlendFactor::one;
    BlendFactor destination_factor = BlendFactor::zero;
};

struct PassSetup {
    bool blended = false;
    bool depth_only = false;
    bool additive_light = false;
    BlendFactor source_factor = BlendFactor::one;
    BlendFactor destination_factor = BlendFactor::zero;
    bool depth_pass = false;
    bool shadow_map_pass = false;
    bool deferred_pass = false;
    bool add_light_pass = false;
    bool point_spot_light_pass = false;
    bool spot_shadow_light_pass = false;
    bool spot_cookie_light_pass = false;
    bool spot_shadow_cookie_light_pass = false;
    bool refraction_mark_pass = false;
    bool fog_requested = false;
    bool ground_fog = false;
    FogOption fog = FogOption::none;
    RenderTargetAttachmentBit pass_flags{};
    RenderTargetAttachmentBit state_flags{};
    LightingMode lighting_mode = LightingMode::none;
    bool reflection = false;
    bool reflection_skips_coat_normal = false;
    bool reflection_in_light_pass = false;
    bool z_feather = false;
    bool alpha_test = false;
    float alpha_reference = 0;
    bool simple_depth_fragment = false;
    bool simple_depth_vertex = false;
    bool simple_shadow_fragment = false;
    bool simple_shadow_vertex = false;
    bool without_depth_texture = false;

    void classify_pass(ShaderProgram const& program, RenderPassOptions const& options, RenderPassKind pass, std::uint32_t shadow);
    void classify_variants(std::uint32_t shadow, FogOption fog_option, LightOption light);
    void classify_reflection(ShaderProgram const& program, RenderPassKind pass);
    void classify_alpha_test(ShaderProgram const& program, RenderPassOptions const& options);
};

bool lit(ColorSource source) {
    return source == ColorSource::constant_lighting || source == ColorSource::standard_lighting || source == ColorSource::bump_lighting;
}

bool is_light_pass(RenderPassKind pass) {
    return pass >= RenderPassKind::point_spot_light && pass <= RenderPassKind::spot_shadow_cookie_light;
}

TransparencyBlend transparency_blend(ShaderProgram const& program) {
    switch (program.transparency_mode) {
    case TransparencyMode::transparency:
        return {.blended = true, .source_factor = BlendFactor::one, .destination_factor = BlendFactor::one_minus_source_alpha};
    case TransparencyMode::fade:
        return {.blended = true, .source_factor = BlendFactor::source_alpha, .destination_factor = BlendFactor::one_minus_source_alpha};
    case TransparencyMode::add:
        return {.blended = true, .source_factor = BlendFactor::one, .destination_factor = BlendFactor::one};
    case TransparencyMode::custom:
        return {.blended = true, .source_factor = program.source_blend_factor, .destination_factor = program.destination_blend_factor};
    default:
        return {};
    }
}

PassAcceptance accept_pass(ShaderProgram const& program, RenderPassOptions const& options, RenderPassKind pass, std::uint32_t shadow,
                           FogOption fog, LightOption light) {
    auto const blend = transparency_blend(program);
    PassAcceptance acceptance = {
        .accepted = true,
        .blended = blend.blended,
        .source_factor = blend.source_factor,
        .destination_factor = blend.destination_factor,
    };
    auto const lighting = lit(program.color_source);
    if (pass == RenderPassKind::deferred) {
        auto const has_variants = fog != FogOption::none || shadow != 0 || light != LightOption::ignore_lights;
        if (has_variants || blend.blended) {
            Tools::intern_error(has_variants ? "Incompatible pass" : "blend not allowed for deferred pass");
        }
        acceptance.blended = false;
        if (!lighting && (light != LightOption::ignore_lights || shadow != 0)) {
            return {};
        }
        return acceptance;
    }
    if (pass == RenderPassKind::refraction_mark && blend.blended) {
        acceptance.source_factor = BlendFactor::one;
        acceptance.destination_factor = BlendFactor::zero;
    }
    acceptance.blended = blend.blended && pass != RenderPassKind::refraction_mark;
    if (lighting) {
        if (pass == RenderPassKind::forward) {
            if (light == LightOption::ignore_lights) {
                return {};
            }
            if (!options.shadows) {
                ASSERT(shadow == 0);
            } else if (shadow == 0) {
                return {};
            }
            return acceptance;
        }
        if (is_light_pass(pass)) {
            if (program.depth_function != CompareFunction::equal && program.depth_function != CompareFunction::less_equal) {
                return {};
            }
            auto const source_factor = acceptance.source_factor;
            if (acceptance.blended && (source_factor == BlendFactor::zero || source_factor == BlendFactor::destination_color ||
                                       source_factor == BlendFactor::destination_alpha || source_factor == BlendFactor::one_minus_destination_alpha ||
                                       source_factor == BlendFactor::one_minus_destination_color)) {
                return {};
            }
            acceptance.additive_light = true;
            return acceptance;
        }
    } else {
        if (is_light_pass(pass)) {
            return {};
        }
        if (light != LightOption::ignore_lights || shadow != 0) {
            return {};
        }
    }
    if (pass == RenderPassKind::shadow_map || pass == RenderPassKind::depth) {
        if (has_flag(program.options, ShaderProgramOption::no_depth_write)) {
            return {};
        }
        acceptance.depth_only = pass == RenderPassKind::depth;
    }
    return acceptance;
}

void PassSetup::classify_pass(ShaderProgram const& program, RenderPassOptions const& options, RenderPassKind pass, std::uint32_t shadow) {
    switch (pass) {
    case RenderPassKind::depth:
        depth_pass = true;
        return;
    case RenderPassKind::shadow_map:
        shadow_map_pass = true;
        return;
    case RenderPassKind::deferred:
        deferred_pass = true;
        return;
    case RenderPassKind::forward:
        fog_requested = options.fog;
        return;
    case RenderPassKind::point_spot_light:
        ASSERT(lit(program.color_source));

        add_light_pass = true;
        point_spot_light_pass = true;
        fog_requested = options.fog;
        return;
    case RenderPassKind::spot_shadow_light:
        ASSERT(lit(program.color_source));

        ASSERT(shadow == 0);
        add_light_pass = true;
        spot_shadow_light_pass = true;
        fog_requested = options.fog;
        return;
    case RenderPassKind::spot_cookie_light:
        ASSERT(lit(program.color_source));

        add_light_pass = true;
        spot_cookie_light_pass = true;
        fog_requested = options.fog;
        return;
    case RenderPassKind::spot_shadow_cookie_light:
        ASSERT(lit(program.color_source));

        ASSERT(shadow == 0);
        add_light_pass = true;
        spot_shadow_cookie_light_pass = true;
        fog_requested = options.fog;
        return;
    case RenderPassKind::refraction_mark:
        refraction_mark_pass = true;
        return;
    }
    throw_runtime_exception("Unknown pass");
}

void PassSetup::classify_variants(std::uint32_t shadow, FogOption fog_option, LightOption light) {
    fog = fog_option;
    if (fog_option == FogOption::ground_fog) {
        fog_requested = false;
        fog = FogOption::none;
        ground_fog = true;
    } else if (fog_option > FogOption::fog) {
        throw_runtime_exception("Unknown fog option");
    }
    if (shadow > 2) {
        throw_runtime_exception("Unknown shadow option");
    }
    if (light == LightOption::without_lights) {
        state_flags = RenderTargetAttachmentBit::any_light;
    } else if (light == LightOption::with_lights) {
        pass_flags = RenderTargetAttachmentBit::any_light;
        state_flags = RenderTargetAttachmentBit::any_light;
    } else if (light != LightOption::ignore_lights) {
        throw_runtime_exception("Unknown light option");
    }
}

LightingMode lighting_mode(ColorSource source, RenderPassKind pass, std::uint32_t shadow) {
    std::uint8_t base = 0;
    if (source == ColorSource::bump_lighting) {
        base = static_cast<std::uint8_t>(LightingMode::bump_black) - 1;
    } else if (source == ColorSource::standard_lighting) {
        base = static_cast<std::uint8_t>(LightingMode::basic_black) - 1;
    } else if (source == ColorSource::constant_lighting) {
        base = static_cast<std::uint8_t>(LightingMode::constant_black) - 1;
    } else {
        return LightingMode::none;
    }
    auto variant = LightingMode::bump_black;
    if (is_light_pass(pass)) {
        variant = static_cast<LightingMode>(pass);
    } else if (pass == RenderPassKind::forward) {
        variant = (shadow & 7) == REALTIME_SHADOWS ? LightingMode::bump_with_shadows : LightingMode::bump_without_shadows;
    } else if (pass == RenderPassKind::deferred) {
        variant = LightingMode::bump_deferred;
    }
    return static_cast<LightingMode>(base + static_cast<std::uint8_t>(variant));
}

void PassSetup::classify_reflection(ShaderProgram const& program, RenderPassKind pass) {
    auto const options = program.options;
    auto const source = program.color_source;
    auto const bump = source == ColorSource::bump_lighting;
    auto const standard = source == ColorSource::standard_lighting;
    auto const forward_or_deferred = pass == RenderPassKind::deferred || pass == RenderPassKind::forward;
    auto from_lighting = false;
    auto skips_coat_normal = false;
    auto always = false;
    if (has_flag(options, ShaderProgramOption::bump_reflection)) {
        if (forward_or_deferred) {
            from_lighting = !bump;
            skips_coat_normal = bump;
        } else if (bump) {
            reflection_in_light_pass = additive_light;
            skips_coat_normal = additive_light;
        } else if (additive_light) {
            reflection_in_light_pass = standard;
            from_lighting = standard;
        }
    } else if (has_flag(options, ShaderProgramOption::reflection)) {
        if (forward_or_deferred) {
            always = true;
        } else {
            from_lighting = (standard || bump) && additive_light;
            reflection_in_light_pass = from_lighting;
        }
    }
    if (always || skips_coat_normal || from_lighting) {
        reflection = true;
        reflection_skips_coat_normal = skips_coat_normal;
        return;
    }
    if (program.tex_unit_count > 3) {
        return;
    }
    if (pass == RenderPassKind::depth || pass == RenderPassKind::shadow_map || pass == RenderPassKind::deferred || pass == RenderPassKind::refraction_mark) {
        return;
    }
    if (!has_flag(options, ShaderProgramOption::z_feather) || !(program.z_feather_fade_distance >= MINIMUM_DIVISOR)) {
        return;
    }
    if (program.transparency_mode != TransparencyMode::fade && program.transparency_mode != TransparencyMode::add &&
        program.transparency_mode != TransparencyMode::custom) {
        return;
    }
    z_feather = engine_option(EngineOption::z_feather);
}

void PassSetup::classify_alpha_test(ShaderProgram const& program, RenderPassOptions const& options) {
    auto const mode = program.transparency_mode;
    auto reference = program.alpha_reference;
    auto tests_alpha = mode == TransparencyMode::cutout || has_flag(program.options, ShaderProgramOption::alpha_test);
    if (!tests_alpha && blended && (shadow_map_pass || depth_pass)) {
        if (mode == TransparencyMode::transparency || mode == TransparencyMode::fade ||
            (mode == TransparencyMode::custom && source_factor == BlendFactor::source_alpha &&
             destination_factor == BlendFactor::one_minus_source_alpha)) {
            tests_alpha = true;
            reference = 0.5f;
        }
    }
    alpha_test = tests_alpha;
    alpha_reference = reference;
    without_depth_texture = !shadow_map_pass;
    if (tests_alpha) {
        return;
    }
    auto const without_lod_fade = !options.lod_cutout_fade;
    auto const undeformed = program.deform_vertices_stage_count == 0 && !options.skinning;
    if (depth_pass && without_lod_fade) {
        simple_depth_fragment = true;
        simple_depth_vertex = undeformed;
    }
    if (shadow_map_pass) {
        without_depth_texture = without_lod_fade;
        if (without_lod_fade) {
            simple_shadow_fragment = true;
            simple_shadow_vertex = undeformed;
        }
    }
}

double to_double(float value) {
    return static_cast<double>(value);
}

void set_stencil_operations(RenderPass& pass, StencilOperation fail, StencilOperation depth_fail, StencilOperation depth_pass, CompareFunction function) {
    pass.stencil_fail = fail;
    pass.stencil_depth_fail = depth_fail;
    pass.stencil_depth_pass = depth_pass;
    pass.stencil_compare = function;
}

void assign_texture(TextureBinding& texture, std::shared_ptr<Texture> source) {
    texture.texture = std::move(source);
}

class RenderPassBuilder {
public:
    RenderPassBuilder(JobState& job, ShaderProgram& program, ShaderCore const* core, Material* material, FilePath const& directory,
                      RenderPassKind pass_index, std::uint32_t shadow, UniversalRenderProgram& universal_program, RenderPassOptions const& options,
                      VertexAttributeArrays& attributes, RenderPass& pass, PassSetup const& setup)
        : job(job), program(program), core(core), material(material), directory(directory), pass_index(pass_index), shadow(shadow),
          universal_program(universal_program), options(options), attributes(attributes), pass(pass), setup(setup),
          environment(universal_program.max_bone_count) {}

    RenderPassBuilder(RenderPassBuilder const&) = delete;
    RenderPassBuilder& operator=(RenderPassBuilder const&) = delete;

    void build();

private:
    bool needs_alpha_textures() const;
    static void set_light_color(std::array<float, 7>& parameters, std::size_t first, Vector3<float> const& color);
    JobState& job;
    ShaderProgram& program;
    ShaderCore const* core;
    Material* material;
    FilePath const& directory;
    RenderPassKind pass_index;
    std::uint32_t shadow;
    UniversalRenderProgram& universal_program;
    RenderPassOptions const& options;
    VertexAttributeArrays& attributes;
    RenderPass& pass;
    PassSetup const& setup;

    std::string text;
    std::string temporary;
    std::string tex_coord_modifier_parameters;
    ShaderDefines vertex_defines;
    ShaderDefines simple_vertex_defines;
    ShaderDefines fragment_defines;
    bool needs_normal = false;
    bool needs_tangent = false;
    bool needs_bitangent = false;
    RenderProgramEnvParams environment;
    std::int32_t fragment_index = 0;
    std::int32_t vertex_index = 0;
    std::array<FilePath, 6> reflection_faces;
    ClassicLocaleScope locale;
    bool alpha_textures = false;
    std::array<std::uint8_t, SAMPLER_COUNT> used_samplers{};
    std::array<std::int32_t, VERTEX_ATTRIBUTE_SLOTS> attribute_arrays{-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
    bool no_pixel_clip = false;
    RenderTargetAttachmentBit pass_flags{};
    RenderTargetAttachmentBit state_flags{};
    bool fragment_position = false;
    bool random_noise = false;
    bool deformed = false;
    bool input_color = false;
    bool positions_in_world = false;
    bool autosprite2 = false;
    bool autosprite3 = false;
    bool position_with_back_side = false;
    std::uint8_t alpha_texture_modulated = 0;
    std::int32_t alpha_texture_unit = -1;
    bool linear = false;
    std::shared_ptr<FrameRenderHelper> water_bump_helper;
    bool parallax_active = false;
    bool mask_sun = false;
    bool material_lighting = false;
    bool material_specular = false;
    bool spot_shadow = false;
    bool spot_cookie = false;
    bool attenuation = false;
    std::array<TexUnit*, 4> units{};
    TexUnit z_feather_unit;
    std::int32_t unit_count = 0;
    std::array<std::int32_t, 4> primary_samplers{-1, -1, -1, -1};
    std::array<std::int32_t, 4> secondary_samplers{-1, -1, -1, -1};
    bool first_coordinates = false;
    bool second_coordinates = false;
    bool third_coordinates = false;
    bool fourth_coordinates = false;
    bool additional_coordinates = false;
    bool screen_depth = false;
    bool animated_tex_coords = false;
    std::int32_t screen_depth_sampler = NO_SAMPLER;
    std::int32_t spot_cookie_sampler = NO_SAMPLER;
    std::int32_t spot_shadow_sampler = NO_SAMPLER;
    std::int32_t attenuation_sampler = NO_SAMPLER;
    bool physically_based = false;
    bool metallic_workflow = false;
    bool specular_energy_conservation = false;
    bool motion_vectors = false;
    MotionVectorMode motion_vector_mode = MotionVectorMode::standard;
    bool motion_stencil = false;
    bool motion_stencil_fallback = false;

    std::int32_t allocate_sampler();
    void add_pixel_clip();
    void add_fog();
    void add_deform_vertices();
    void add_deform_vertices_stage(DeformVerticesStage const& stage, std::uint32_t stage_index);
    void read_core_settings();
    void add_color_source();
    void add_constant_lighting();
    void add_standard_lighting();
    void add_bump_lighting();
    void add_bump_units();
    void finish_simple_color();
    void add_entity_color_parameter(std::int32_t& index, ShaderDefines& defines, EnvParam& gamma, EnvParam& linear_rgb_to_gamma,
                                    EnvParam& linear_color, std::int32_t color, bool warns);
    void register_light_parameters(std::array<EnvParam*, 4> const& parameters);
    void register_additional_light_parameters();
    void add_alpha_source();
    void collect_tex_units();
    void add_z_feather();
    void add_tex_units();
    void add_tex_coord_generation(TexUnit const& unit, std::int32_t unit_index);
    void add_tex_coord_modifiers(TexUnit& unit, std::int32_t unit_index);
    void add_tex_unit_fetch(TexUnit const& unit, std::int32_t unit_index);
    void add_light_samplers();
    void add_engine_samplers();
    void add_shader_core();
    void add_alpha_test();
    void add_lighting_preparation();
    void set_color_targets();
    void add_reflection();
    void add_reflection_core(bool global);
    void add_reflection_mask(char const* instanced_mask, char const* global_mask, char const* sun_mask, bool global);
    void add_reflection_fade();
    void add_reflection_texture(bool global, std::vector<FilePath> const& paths, TextureFlag load_flags);
    void add_motion_vectors_and_deferred();
    void add_vertex_inputs();
    void add_vertex_input(std::int8_t& array, std::int32_t& next, char const* name);
    void add_light_type();
    void set_pass_state();
    void set_material_colors();
    void add_shadow_defines();
    void set_pass_flags();
    void add_final_samplers();
    void set_shader_stages();
    void add_vertex_parameters();
    void add_fragment_parameters();
    void add_textures();
    void bind_tex_unit(TexUnit const& unit, std::int32_t unit_index);
    void bind_generic_texture(TexUnit const& unit, std::int32_t sampler);
    void bind_cube_map(TexUnit const& unit, std::int32_t sampler);
    void bind_entity(TexUnit const& unit, std::int32_t sampler);
};

std::int32_t RenderPassBuilder::allocate_sampler() {
    for (std::uint32_t slot = 0; slot < SAMPLER_COUNT; ++slot) {
        if (used_samplers[slot] == 0) {
            used_samplers[slot] = 1;
            return static_cast<std::int32_t>(slot);
        }
    }
    Tools::intern_error("not enough free samplers");
}

bool RenderPassBuilder::needs_alpha_textures() const {
    auto const mode = program.transparency_mode;
    if (mode == TransparencyMode::cutout || mode == TransparencyMode::transparency || mode == TransparencyMode::fade) {
        return true;
    }
    if (program.transparency_mode == TransparencyMode::custom) {
        auto const source = program.source_blend_factor;
        auto const destination = program.destination_blend_factor;
        if (source == BlendFactor::source_alpha || source == BlendFactor::one_minus_source_alpha || destination == BlendFactor::source_alpha ||
            destination == BlendFactor::one_minus_source_alpha) {
            return true;
        }
    }
    if (has_flag(program.options, ShaderProgramOption::alpha_test)) {
        return true;
    }
    return !program.shader_core.empty();
}

void RenderPassBuilder::set_light_color(std::array<float, 7>& parameters, std::size_t first, Vector3<float> const& color) {
    parameters[first] = color.x;
    parameters[first + 1] = color.y;
    parameters[first + 2] = color.z;
}

void RenderPassBuilder::build() {
    pass_flags = setup.pass_flags;
    state_flags = setup.state_flags;
    alpha_textures = needs_alpha_textures();
    add_pixel_clip();
    add_fog();
    add_deform_vertices();
    read_core_settings();
    add_color_source();
    add_alpha_source();
    collect_tex_units();
    add_z_feather();
    add_tex_units();
    add_light_samplers();
    add_engine_samplers();
    add_shader_core();
    add_alpha_test();
    add_lighting_preparation();
    set_color_targets();
    add_reflection();
    add_motion_vectors_and_deferred();
    add_vertex_inputs();
    add_light_type();
    set_pass_state();
    set_material_colors();
    add_shadow_defines();
    set_pass_flags();
    add_final_samplers();
    set_shader_stages();
    add_textures();
}

void RenderPassBuilder::add_pixel_clip() {
    no_pixel_clip = setup.depth_pass || has_flag(program.options, ShaderProgramOption::no_pixel_clip) || setup.deferred_pass;
    if (no_pixel_clip) {
        return;
    }
    vertex_defines.define("PIXELCLIP");
    fragment_defines.define("PIXELCLIP");
}

void RenderPassBuilder::add_fog() {
    if (setup.ground_fog) {
        fragment_defines.define("GROUNDFOG");
        environment.fragment_ground_fog_plane.register_parameter(fragment_index, fragment_defines);
        environment.fragment_ground_fog.register_parameter(fragment_index, fragment_defines);
        if (setup.add_light_pass) {
            fragment_defines.define("GROUNDFOG_FOR_ADD_LIGHT");
        }
        pass_flags |= RenderTargetAttachmentBit::ground_fog;
        state_flags |= RenderTargetAttachmentBit::ground_fog;
    } else if (setup.fog != FogOption::none) {
        state_flags |= RenderTargetAttachmentBit::ground_fog;
    }
    if (setup.fog_requested && (setup.fog != FogOption::none || !setup.ground_fog)) {
        fragment_defines.define("FOG");
        environment.fragment_fog.register_parameter(fragment_index, fragment_defines);
        if (setup.add_light_pass) {
            fragment_defines.define("FOG_FOR_ADD_LIGHT");
        }
    }
    if (options.lod_cutout_fade) {
        fragment_defines.define_with_text("LOD_CUTOUT_FADE_SAMPLING", "randomNoiseTexture");
    }
    fragment_position = options.lod_cutout_fade;
    random_noise = options.lod_cutout_fade;
}

void RenderPassBuilder::add_deform_vertices() {
    if (options.skinning) {
        if (options.depth_pass) {
            attributes.deformed = true;
        }
        environment.bone_matrices.register_parameter(vertex_index, vertex_defines);
        std::array<char, 0x100> size{};
        std::snprintf(size.data(), size.size(), "%d", environment.bone_matrices.register_count);
        vertex_defines.define_with_text("BONE_MATRICES_SIZE", size.data());
        vertex_defines.define("DEFORMVERTICES1_SKINNING");
        return;
    }
    auto const stage_count = program.deform_vertices_stage_count;
    if (stage_count >= 1 && options.depth_pass) {
        attributes.deformed = true;
    }
    if (stage_count < 1) {
        return;
    }
    for (std::uint32_t stage_index = 0; stage_index != static_cast<std::uint8_t>(stage_count); ++stage_index) {
        add_deform_vertices_stage(program.deform_vertices_stages[stage_index], stage_index);
    }
}

void RenderPassBuilder::add_deform_vertices_stage(DeformVerticesStage const& stage, std::uint32_t stage_index) {
    auto const type = stage.type;
    auto const instanced = pass.instance_rendering;
    auto& setup_count = environment.deform_vertices_stage_count;
    if (type == DeformVerticesType::plant && stage_index == 0) {
        auto& parameter = instanced ? environment.vertex_plant_instanced : environment.vertex_plant;
        if (parameter.register_parameter(vertex_index, vertex_defines)) {
            parameter.values = PlantWindParameters{.frequency = stage.parameters[0], .strength = stage.parameters[1]};
        }
        vertex_defines.define(instanced ? "DEFORMVERTICES1_PLANT_INSTANCED" : "DEFORMVERTICES1_PLANT");
        return;
    }
    if (type == DeformVerticesType::move) {
        format_text(text, "DEFORMVERTICES%d_MOVE", stage_index + 1);
        vertex_defines.define_named(text);
        auto& parameter = environment.deform_vertices[setup_count].move;
        if (!parameter.has_name()) {
            std::array<char, 0x100> name{};
            std::snprintf(name.data(), name.size(), "DEFORMVERTICES%d_MOVE_PARAM", setup_count + 1);
            parameter.set_generated_name(name.data(), 0x2c, 1);
        }
        if (parameter.register_parameter(vertex_index, vertex_defines)) {
            set_move_deform_parameters(parameter, stage);
        }
        setup_count = static_cast<std::uint8_t>(setup_count + 1);
        deformed = true;
        return;
    }
    if (type == DeformVerticesType::rotate) {
        format_text(text, "DEFORMVERTICES%d_ROTATE", stage_index + 1);
        vertex_defines.define_named(text);
        auto& parameter = environment.deform_vertices[setup_count].rotate;
        if (!parameter.has_name()) {
            std::array<char, 0x100> name{};
            std::snprintf(name.data(), name.size(), "DEFORMVERTICES%d_ROTATE_MATRIX", setup_count + 1);
            parameter.set_generated_name(name.data(), 0x2b, 3);
        }
        if (parameter.register_parameter(vertex_index, vertex_defines)) {
            parameter.values = RotationParameters{
                .frequency = stage.parameters[5],
                .phase = stage.parameters[4],
                .axis = {.x = stage.parameters[0], .y = stage.parameters[1], .z = stage.parameters[2]},
            };
        }
        setup_count = static_cast<std::uint8_t>(setup_count + 1);
        deformed = true;
        return;
    }
    if (stage_index != 0) {
        log_error("Internal error: unsupported deformvertices stage: %d (%d)\n", static_cast<std::int32_t>(type), stage_index);
        return;
    }
    switch (type) {
    case DeformVerticesType::wave: {
        environment.vertex_time.register_parameter(vertex_index, vertex_defines);
        vertex_defines.define("DEFORMVERTICES1_WAVE");
        auto const divisor = stage.parameters[0];
        auto const inverse = 1.0f / divisor;
        auto const frequency = !(divisor >= MINIMUM_DIVISOR) ? 0.0f : inverse;
        format_text(text, "{%g,0,%g,0}", to_double(frequency), to_double(stage.parameters[4]));
        vertex_defines.define_with_value("DEFORMVERTICES1_WAVE_CONST1", text);
        format_text(text, "{%g,%g,%g,%g}", to_double(stage.parameters[3]), to_double(stage.parameters[6]), to_double(stage.parameters[4]),
                    to_double(stage.parameters[5]));
        vertex_defines.define_with_value("DEFORMVERTICES1_WAVE_CONST2", text);
        needs_normal = true;
        position_with_back_side = true;
        deformed = true;
        return;
    }
    case DeformVerticesType::tree_it_tree:
    case DeformVerticesType::tree_it_leaf:
        if (instanced) {
            return;
        }
        if (type == DeformVerticesType::tree_it_leaf) {
            position_with_back_side = true;
        }
        environment.vertex_model_matrix.register_parameter(vertex_index, vertex_defines);
        if (environment.vertex_tree_it_wind.register_parameter(vertex_index, vertex_defines)) {
            set_tree_it_wind_parameters(environment.vertex_tree_it_wind, stage);
        }
        vertex_defines.define("DEFORMVERTICES1_TREE_IT_PLANT");
        vertex_defines.define(type == DeformVerticesType::tree_it_tree ? "DEFORMVERTICES1_TREE_IT_PLANT_TREE" : "DEFORMVERTICES1_TREE_IT_PLANT_LEAF");
        vertex_defines.define("DEFORMVERTICES_POS_IS_IN_WORLD_COORD");
        needs_normal = true;
        input_color = true;
        positions_in_world = true;
        deformed = true;
        return;
    case DeformVerticesType::autosprite:
        ASSERT(setup_count == 0);
        if (instanced) {
            vertex_defines.define("DEFORMVERTICES1_AUTOSPRITE1_INSTANCED");
            attributes.flags |= ShaderFlag::camera_relative_instances;
        } else {
            vertex_defines.define("DEFORMVERTICES1_AUTOSPRITE1");
            environment.deform_vertices[setup_count].autosprite.register_parameter(vertex_index, vertex_defines);
        }
        fragment_defines.define("AUTOSPRITE");
        setup_count = static_cast<std::uint8_t>(setup_count + 1);
        attributes.flags |= ShaderFlag::autosprite;
        attributes.position_encoding = PositionEncoding::autosprite;
        return;
    case DeformVerticesType::autosprite2:
        ASSERT(setup_count == 0);
        if (instanced) {
            vertex_defines.define("DEFORMVERTICES1_AUTOSPRITE2_INSTANCED");
            attributes.flags |= ShaderFlag::no_inverse_matrix;
        } else {
            vertex_defines.define("DEFORMVERTICES1_AUTOSPRITE2");
        }
        environment.shadow_safe_view_position.register_parameter(vertex_index, vertex_defines);
        fragment_defines.define("AUTOSPRITE");
        setup_count = static_cast<std::uint8_t>(setup_count + 1);
        attributes.flags |= ShaderFlag::autosprite;
        attributes.position_encoding = PositionEncoding::autosprite2;
        autosprite2 = true;
        return;
    case DeformVerticesType::autosprite3:
        ASSERT(setup_count == 0);
        ASSERT(!instanced);
        vertex_defines.define("DEFORMVERTICES1_AUTOSPRITE3");
        environment.deform_vertices[setup_count].autosprite.register_parameter(vertex_index, vertex_defines);
        fragment_defines.define("AUTOSPRITE");
        setup_count = static_cast<std::uint8_t>(setup_count + 1);
        attributes.position_encoding = PositionEncoding::autosprite3;
        autosprite3 = true;
        return;
    default:
        log_error("Internal error: unsupported deformvertices stage: %d (%d)\n", static_cast<std::int32_t>(type), stage_index);
        return;
    }
}

void RenderPassBuilder::read_core_settings() {
    if (core == nullptr) {
        return;
    }
    if (setup.alpha_test) {
        alpha_texture_modulated = core->alpha_texture_modulated;
        alpha_texture_unit = core->alpha_texture_unit;
    }
    linear = core->linear;
    if (has_flag(program.options, ShaderProgramOption::linear_rgb_to_gamma) && !core->linear) {
        add_job_warning_formatted(job, "%s", "Internal warning: not implemented linear RGB to gamma shader core conversion");
        linear = false;
    }
}

void RenderPassBuilder::add_entity_color_parameter(std::int32_t& index, ShaderDefines& defines, EnvParam& gamma, EnvParam& linear_rgb_to_gamma,
                                                   EnvParam& linear_color, std::int32_t color, bool warns) {
    auto const converts = has_flag(program.options, ShaderProgramOption::linear_rgb_to_gamma);
    EnvParam* parameter = &gamma;
    if (linear) {
        parameter = converts ? &linear_rgb_to_gamma : &linear_color;
    } else if (warns && converts) {
        add_job_warning_formatted(job, "%s", "Internal warning: not implemented linear RGB to gamma shader core conversion");
    }
    if (parameter->register_parameter(index, defines)) {
        parameter->values = EntityColorParameters{.color = static_cast<std::uint32_t>(color)};
    }
}

void RenderPassBuilder::finish_simple_color() {
    if (setup.deferred_pass) {
        needs_normal = true;
        fragment_defines.define("FP_COLORGEN_SIMPLE_DEFERRED");
        return;
    }
    fragment_defines.define("FP_COLORGEN_SIMPLE");
}

void RenderPassBuilder::register_light_parameters(std::array<EnvParam*, 4> const& parameters) {
    for (auto* parameter : parameters) {
        parameter->register_parameter(fragment_index, fragment_defines);
    }
}

void RenderPassBuilder::register_additional_light_parameters() {
    register_light_parameters({&environment.fragment_current_light_position, &environment.fragment_current_light_diffuse,
                               &environment.fragment_current_light_special_attenuation, &environment.fragment_current_light_spot_direction});
    register_light_parameters({&environment.fragment_first_extra_light_position, &environment.fragment_first_extra_light_diffuse,
                               &environment.fragment_first_extra_light_special_attenuation, &environment.fragment_first_extra_light_spot_direction});
    register_light_parameters({&environment.fragment_second_extra_light_position, &environment.fragment_second_extra_light_diffuse,
                               &environment.fragment_second_extra_light_special_attenuation,
                               &environment.fragment_second_extra_light_spot_direction});
}

void RenderPassBuilder::add_color_source() {
    auto const gamma_to_linear = !has_flag(program.options, ShaderProgramOption::linear_rgb_to_gamma) && linear;
    switch (program.color_source) {
    case ColorSource::constant: {
        auto red = program.color_parameters.x;
        auto green = program.color_parameters.y;
        auto blue = program.color_parameters.z;
        if (gamma_to_linear) {
            red = srgb_to_linear(red);
            green = srgb_to_linear(green);
            blue = srgb_to_linear(blue);
        }
        if (red == green && green == blue) {
            format_text(text, "%g", to_double(red));
        } else {
            format_text(text, "{%g,%g,%g,1}", to_double(red), to_double(green), to_double(blue));
        }
        vertex_defines.define_with_value("RGBGEN_CONST", text);
        fragment_defines.define("FP_COLORGEN_SIMPLE");
        finish_simple_color();
        return;
    }
    case ColorSource::constant_lighting:
        add_constant_lighting();
        return;
    case ColorSource::standard_lighting:
        add_standard_lighting();
        return;
    case ColorSource::bump_lighting:
        add_bump_lighting();
        return;
    case ColorSource::wave: {
        auto& parameter = environment.color_wave;
        if (parameter.register_parameter(vertex_index, vertex_defines)) {
            parameter.values = WaveformParameters{
                .function = program.color_wave_function,
                .base = program.color_parameters.x,
                .amplitude = program.color_parameters.y,
                .phase = program.color_parameters.z,
                .frequency = program.color_parameters.w,
            };
        }
        vertex_defines.define("RGBGEN_WAVE");
        if (gamma_to_linear) {
            vertex_defines.define("RGB_GAMMA_TO_LINEAR");
        }
        finish_simple_color();
        return;
    }
    case ColorSource::vertex:
        vertex_defines.define("RGBGEN_VERTEX");
        if (gamma_to_linear) {
            vertex_defines.define("RGB_GAMMA_TO_LINEAR");
        }
        finish_simple_color();
        input_color = true;
        return;
    case ColorSource::entity:
        add_entity_color_parameter(vertex_index, vertex_defines, environment.entity_color, environment.entity_color_linear_rgb_to_gamma,
                                   environment.linear_entity_color, 0, true);
        vertex_defines.define("RGBGEN_ENTITY");
        finish_simple_color();
        return;
    }
}

void RenderPassBuilder::add_constant_lighting() {
    auto const mode = setup.lighting_mode;
    ASSERT(mode != LightingMode::none);
    ASSERT(mode >= LightingMode::constant_black && mode <= LightingMode::constant_deferred);
    auto const additional = "RGBGEN_CONSTLIGHTING_ADDITIONAL_POINTSPOT_OR_SPOT_COOKIE_OR_SPOT_SHADOW";
    switch (mode) {
    case LightingMode::constant_with_shadows:
    case LightingMode::constant_without_shadows:
        vertex_defines.define_with_text("RGBGEN_CONST", "1");
        fragment_defines.define(mode == LightingMode::constant_with_shadows ? "FP_COLORGEN_CONSTLIGHTING_SINGLE_LIGHT_WITH_SHADOWS"
                                                                            : "FP_COLORGEN_CONSTLIGHTING_SINGLE_LIGHT_WITHOUT_SHADOWS");
        environment.fragment_constant_lighting_diffuse.register_parameter(fragment_index, fragment_defines);
        environment.fragment_constant_lighting_ambient.register_parameter(fragment_index, fragment_defines);
        material_specular = true;
        return;
    case LightingMode::constant_additional_point_spot:
        vertex_defines.define(additional);
        fragment_defines.define("FP_COLORGEN_CONSTLIGHTING_ADDITIONAL_POINTSPOT");
        register_additional_light_parameters();
        material_lighting = true;
        attenuation = true;
        return;
    case LightingMode::constant_additional_spot_shadow:
    case LightingMode::constant_additional_spot_cookie:
    case LightingMode::constant_additional_spot_shadow_cookie:
        vertex_defines.define(additional);
        if (mode == LightingMode::constant_additional_spot_shadow) {
            fragment_defines.define("FP_COLORGEN_CONSTLIGHTING_ADDITIONAL_SPOTSHADOW");
        } else if (mode == LightingMode::constant_additional_spot_cookie) {
            fragment_defines.define("FP_COLORGEN_CONSTLIGHTING_ADDITIONAL_SPOTCOOKIE");
        } else {
            fragment_defines.define("FP_COLORGEN_CONSTLIGHTING_ADDITIONAL_SPOTSHADOW_COOKIE");
        }
        register_light_parameters({&environment.fragment_current_light_position, &environment.fragment_current_light_diffuse,
                                   &environment.fragment_current_light_special_attenuation, &environment.fragment_current_light_spot_direction});
        material_lighting = true;
        spot_shadow = mode != LightingMode::constant_additional_spot_cookie;
        spot_cookie = mode != LightingMode::constant_additional_spot_shadow;
        attenuation = true;
        return;
    case LightingMode::constant_deferred:
        vertex_defines.define("RGBGEN_STANDARDLIGHTING_SINGLE_LIGHT");
        fragment_defines.define("FP_COLORGEN_CONSTLIGHTING_DEFERRED");
        material_specular = true;
        needs_normal = true;
        return;
    default:
        vertex_defines.define_with_text("RGBGEN_CONST", "0");
        fragment_defines.define("FP_COLORGEN_SIMPLE");
        return;
    }
}

void RenderPassBuilder::add_standard_lighting() {
    auto const mode = setup.lighting_mode;
    ASSERT(mode != LightingMode::none);
    ASSERT(mode >= LightingMode::basic_black && mode <= LightingMode::basic_deferred);
    switch (mode) {
    case LightingMode::basic_with_shadows:
    case LightingMode::basic_without_shadows:
    case LightingMode::basic_deferred:
        vertex_defines.define("RGBGEN_STANDARDLIGHTING_SINGLE_LIGHT");
        if (mode == LightingMode::basic_with_shadows) {
            fragment_defines.define("FP_COLORGEN_STANDARDLIGHTING_WITH_SHADOWS");
        } else if (mode == LightingMode::basic_without_shadows) {
            fragment_defines.define("FP_COLORGEN_STANDARDLIGHTING_WITHOUT_SHADOWS");
        } else {
            fragment_defines.define("FP_COLORGEN_STANDARDLIGHTING_DEFERRED");
        }
        material_lighting = true;
        needs_normal = true;
        if (has_flag(program.options, ShaderProgramOption::mask_sun_with_vertex_alpha)) {
            vertex_defines.define("RGBGEN_LIGHTING_MASK_SUN_WITH_VERTEX_ALPHA");
            fragment_defines.define("FP_MASK_SUN_WITH_VERTEX_ALPHA");
            mask_sun = true;
            input_color = true;
        }
        return;
    case LightingMode::basic_additional_point_spot:
        vertex_defines.define("RGBGEN_STANDARDLIGHTING_ADDITIONAL");
        fragment_defines.define("FP_COLORGEN_STANDARDLIGHTING_ADDITIONAL_POINTSPOT");
        register_additional_light_parameters();
        material_lighting = true;
        needs_normal = true;
        attenuation = true;
        return;
    case LightingMode::basic_additional_spot_shadow:
    case LightingMode::basic_additional_spot_cookie:
    case LightingMode::basic_additional_spot_shadow_cookie:
        vertex_defines.define("RGBGEN_STANDARDLIGHTING_ADDITIONAL");
        if (mode == LightingMode::basic_additional_spot_shadow) {
            fragment_defines.define("FP_COLORGEN_STANDARDLIGHTING_ADDITIONAL_SPOTSHADOW");
        } else if (mode == LightingMode::basic_additional_spot_cookie) {
            fragment_defines.define("FP_COLORGEN_STANDARDLIGHTING_ADDITIONAL_SPOTCOOKIE");
        } else {
            fragment_defines.define("FP_COLORGEN_STANDARDLIGHTING_ADDITIONAL_SPOTSHADOW_COOKIE");
        }
        register_light_parameters({&environment.fragment_current_light_position, &environment.fragment_current_light_diffuse,
                                   &environment.fragment_current_light_special_attenuation, &environment.fragment_current_light_spot_direction});
        material_lighting = true;
        needs_normal = true;
        spot_shadow = mode != LightingMode::basic_additional_spot_cookie;
        spot_cookie = mode != LightingMode::basic_additional_spot_shadow;
        attenuation = true;
        return;
    default:
        vertex_defines.define_with_text("RGBGEN_CONST", "0");
        fragment_defines.define("FP_COLORGEN_SIMPLE");
        return;
    }
}

void RenderPassBuilder::add_bump_lighting() {
    auto const mode = setup.lighting_mode;
    ASSERT(mode != LightingMode::none);
    ASSERT(mode <= LightingMode::bump_deferred);
    switch (mode) {
    case LightingMode::bump_with_shadows:
    case LightingMode::bump_without_shadows:
    case LightingMode::bump_deferred:
        vertex_defines.define("RGBGEN_BUMPLIGHTING");
        if (mode == LightingMode::bump_with_shadows) {
            fragment_defines.define("FP_COLORGEN_BUMPLIGHTING_WITH_SHADOWS");
        } else if (mode == LightingMode::bump_without_shadows) {
            fragment_defines.define("FP_COLORGEN_BUMPLIGHTING_WITHOUT_SHADOWS");
        } else {
            fragment_defines.define("FP_COLORGEN_BUMPLIGHTING_DEFERRED");
        }
        if (has_flag(program.options, ShaderProgramOption::mask_sun_with_vertex_alpha)) {
            vertex_defines.define("RGBGEN_LIGHTING_MASK_SUN_WITH_VERTEX_ALPHA");
            fragment_defines.define("FP_MASK_SUN_WITH_VERTEX_ALPHA");
            mask_sun = true;
            input_color = true;
        }
        break;
    case LightingMode::bump_additional_point_spot:
        vertex_defines.define("RGBGEN_BUMPLIGHTING_ADDITIONAL_POINTSPOT");
        fragment_defines.define("FP_COLORGEN_BUMPLIGHTING_ADDITIONAL_POINTSPOT");
        register_light_parameters({&environment.fragment_current_light_position, &environment.fragment_current_light_spot_direction,
                                   &environment.fragment_current_light_special_attenuation, &environment.fragment_current_light_diffuse});
        attenuation = true;
        break;
    case LightingMode::bump_additional_spot_shadow:
    case LightingMode::bump_additional_spot_cookie:
    case LightingMode::bump_additional_spot_shadow_cookie:
        vertex_defines.define("RGBGEN_BUMPLIGHTING_ADDITIONAL_POINTSPOT");
        if (mode == LightingMode::bump_additional_spot_shadow) {
            fragment_defines.define("FP_COLORGEN_BUMPLIGHTING_ADDITIONAL_SPOTSHADOW");
        } else if (mode == LightingMode::bump_additional_spot_cookie) {
            fragment_defines.define("FP_COLORGEN_BUMPLIGHTING_ADDITIONAL_SPOTCOOKIE");
        } else {
            fragment_defines.define("FP_COLORGEN_BUMPLIGHTING_ADDITIONAL_SPOTSHADOW_COOKIE");
        }
        register_light_parameters({&environment.fragment_current_light_position, &environment.fragment_current_light_spot_direction,
                                   &environment.fragment_current_light_diffuse, &environment.fragment_current_light_special_attenuation});
        spot_shadow = mode != LightingMode::bump_additional_spot_cookie;
        spot_cookie = mode != LightingMode::bump_additional_spot_shadow;
        attenuation = true;
        break;
    default:
        vertex_defines.define_with_text("RGBGEN_CONST", "0");
        fragment_defines.define("FP_COLORGEN_SIMPLE");
        return;
    }
    add_bump_units();
    material_lighting = true;
}

void RenderPassBuilder::add_bump_units() {
    auto const count = program.tex_unit_count;
    if (count < 1) {
        Tools::intern_error("no bumpmode found");
    }
    auto parallax_units = 0;
    auto other_units = 0;
    auto parallax = false;
    auto parallax_scale = 0.0f;
    std::int32_t first_bump_unit = -1;
    std::int32_t last_bump_unit = -1;
    for (std::int32_t index = 0; index != static_cast<std::uint8_t>(count); ++index) {
        auto const& unit = program.tex_units[static_cast<std::size_t>(index)];
        auto const bump_mode = unit.bump_mode;
        if (bump_mode == BumpMode::normal_with_parallax || bump_mode == BumpMode::height_with_parallax) {
            parallax_scale = unit.parallax_scale;
            ++parallax_units;
            if (first_bump_unit == -1) {
                first_bump_unit = index;
            }
            parallax = true;
            last_bump_unit = index;
        } else if (bump_mode == BumpMode::normal_gloss || bump_mode == BumpMode::height_gloss) {
            ++other_units;
            if (first_bump_unit == -1) {
                first_bump_unit = index;
            }
            last_bump_unit = index;
        }
    }
    if (parallax_units > 1) {
        Tools::intern_error("too many parallax bumpmode units");
    }
    if (parallax_units == 1 && other_units > 0) {
        Tools::intern_error("parallax bumpmode unit and other non-parallax bumpmode units not supported");
    }
    if (parallax_units + other_units == 0) {
        Tools::intern_error("no bumpmode found");
    }
    std::string code;
    for (std::int32_t index = 0; index < program.tex_unit_count; ++index) {
        auto const& unit = program.tex_units[static_cast<std::size_t>(index)];
        if (unit.bump_mode == BumpMode::none || unit.bump_mode > BumpMode::height_with_parallax) {
            continue;
        }
        environment.generate_bump_map_code(fragment_index, vertex_defines, fragment_defines, needs_normal, needs_tangent, needs_bitangent, unit, index, first_bump_unit == index, last_bump_unit == index, parallax, parallax_active, water_bump_helper, code, parallax_scale);
    }
}

void RenderPassBuilder::add_alpha_source() {
    switch (program.alpha_source) {
    case AlphaSource::constant:
        format_text(text, "%g", to_double(unit_clamped(program.alpha_parameters.x)));
        vertex_defines.define_with_value("ALPHAGEN_CONST", text);
        return;
    case AlphaSource::wave: {
        auto& parameter = environment.alpha_wave;
        if (parameter.register_parameter(vertex_index, vertex_defines)) {
            parameter.values = WaveformParameters{
                .function = program.alpha_wave_function,
                .base = program.alpha_parameters.x,
                .amplitude = program.alpha_parameters.y,
                .phase = program.alpha_parameters.z,
                .frequency = program.alpha_parameters.w,
            };
        }
        vertex_defines.define("ALPHAGEN_WAVE");
        return;
    }
    case AlphaSource::vertex:
        vertex_defines.define("ALPHAGEN_VERTEX");
        input_color = true;
        return;
    case AlphaSource::depth:
        format_text(text, "{%g,%g,0,0}", to_double(program.alpha_parameters.x), to_double(program.alpha_parameters.y));
        vertex_defines.define_with_value("ALPHAGEN_DEPTH", text);
        return;
    case AlphaSource::view_dot_normal:
        needs_normal = true;
        format_text(text, "{%g,0,0,0}", to_double(program.alpha_parameters.x));
        vertex_defines.define_with_value("ALPHAGEN_VIEWDOTNORMAL_CONST", text);
        vertex_defines.define("ALPHAGEN_VIEWDOTNORMAL");
        return;
    case AlphaSource::position_dot_normal:
        needs_normal = true;
        format_text(text, "{%g,0,0,0}", to_double(program.alpha_parameters.x));
        vertex_defines.define_with_value("ALPHAGEN_POSDOTNORMAL_CONST", text);
        vertex_defines.define("ALPHAGEN_POSDOTNORMAL");
        return;
    case AlphaSource::entity:
        add_entity_color_parameter(vertex_index, vertex_defines, environment.entity_color, environment.entity_color_linear_rgb_to_gamma,
                                   environment.linear_entity_color, 0, false);
        vertex_defines.define("ALPHAGEN_ENTITY");
        return;
    case AlphaSource::vertex_red:
        vertex_defines.define("ALPHAGEN_VERTEX_RED");
        input_color = true;
        return;
    }
}

void RenderPassBuilder::collect_tex_units() {
    z_feather_unit.reset();
    auto const count = program.tex_unit_count;
    unit_count = count < 4 ? count : 4;
    for (std::int32_t index = 0; index < unit_count; ++index) {
        units[static_cast<std::size_t>(index)] = &program.tex_units[static_cast<std::size_t>(index)];
    }
}

void RenderPassBuilder::add_z_feather() {
    if (!setup.z_feather || program.tex_unit_count >= 4) {
        return;
    }
    auto const options_value = program.options;
    units[static_cast<std::size_t>(unit_count)] = &z_feather_unit;
    z_feather_unit.tc_gen = has_flag(options_value, ShaderProgramOption::z_feather_autoscale) ? TcGen::z_feather_with_scale : TcGen::z_feather;
    z_feather_unit.set_screen_depth();
    environment.eye_z_to_normalized.register_parameter(fragment_index, fragment_defines);
    auto const fade_distance = program.z_feather_fade_distance;
    format_text(text, "t0.x = tTex%d.x; ", unit_count);
    text.append("t0.x = t0.x + iColor1.z; t0.y = -iColor1.z - pEyeZToNormParam.w; ");
    if (has_flag(options_value, ShaderProgramOption::z_feather_autoscale)) {
        ASSERT(static_cast<std::uint8_t>(unit_count) < 4);
        std::array<char, 100> coordinate{};
        std::snprintf(coordinate.data(), coordinate.size(), "iTex%d", unit_count);
        format_text(temporary, "t0.xy = t0 * %s.x; ", coordinate.data());
        text.append(temporary.data(), temporary.size());
    }
    format_text(temporary, "t0.xy = mul_sat(t0, %g); ", to_double(1.0f / std::fmax(fade_distance, MINIMUM_DIVISOR)));
    text.append(temporary.data(), temporary.size());
    text.append("t0.x = t0.x * t0.y; ");
    text.append(program.transparency_mode == TransparencyMode::add ? "tPrev = tPrev * t0.x; " : "tPrev.w = tPrev.w * t0.x; ");
    fragment_defines.define_with_value("ZFEATHER_CORE", text);
    ++unit_count;
}

void RenderPassBuilder::add_tex_units() {
    for (std::int32_t unit_index = 0; unit_index < unit_count; ++unit_index) {
        auto& unit = *units[static_cast<std::size_t>(unit_index)];
        add_tex_coord_generation(unit, unit_index);
        add_tex_coord_modifiers(unit, unit_index);
        add_tex_unit_fetch(unit, unit_index);
    }
}

void RenderPassBuilder::add_tex_coord_generation(TexUnit const& unit, std::int32_t unit_index) {
    auto define_coordinate = [&] {
        format_text(text, "TEXCOORD%d", unit_index);
        vertex_defines.define_named(text);
        fragment_defines.define_named(text);
    };
    auto define_generation = [&](char const* format) {
        format_text(text, format, unit_index);
        vertex_defines.define_named(text);
    };
    auto define_vector = [&](char const* name, char const* format) {
        format_text(text, name, unit_index);
        format_text(temporary, format, to_double(unit.tc_gen_s.x), to_double(unit.tc_gen_s.y), to_double(unit.tc_gen_s.z),
                    to_double(unit.tc_gen_t.x), to_double(unit.tc_gen_t.y), to_double(unit.tc_gen_t.z));
        vertex_defines.define_named_with_value(text, temporary);
    };
    switch (unit.tc_gen) {
    case TcGen::base:
        define_generation("TEXCOORD%d_GEN_UV1");
        define_coordinate();
        first_coordinates = true;
        return;
    case TcGen::lightmap_coord:
        define_generation("TEXCOORD%d_GEN_UV2");
        define_coordinate();
        second_coordinates = true;
        return;
    case TcGen::third_coordinate:
        define_generation("TEXCOORD%d_GEN_UV3");
        define_coordinate();
        third_coordinates = true;
        return;
    case TcGen::fourth_coordinate:
        define_generation("TEXCOORD%d_GEN_UV4");
        define_coordinate();
        fourth_coordinates = true;
        return;
    case TcGen::vector:
        define_vector("TEXCOORD%d_GEN_VECTOR", "t1.x = dp3({%g,%g,%g,0}, tPos); t1.y = dp3({%g,%g,%g,0}, tPos); t1.zw = {0,0,0,1};");
        define_coordinate();
        return;
    case TcGen::environment:
        needs_normal = true;
        vertex_defines.define("NORMALIZE_POS_EYE");
        vertex_defines.define("TRANSFORM_NORMAL_EYE");
        vertex_defines.define("NORMALIZE_NORMAL_EYE");
        vertex_defines.define("TCGEN_ENVIRONMENT");
        define_generation("TEXCOORD%d_GEN_ENVIRONMENT");
        define_coordinate();
        return;
    case TcGen::reflection:
        needs_normal = true;
        vertex_defines.define("NORMALIZE_POS_EYE");
        vertex_defines.define("TRANSFORM_NORMAL_EYE");
        vertex_defines.define("NORMALIZE_NORMAL_EYE");
        define_generation("TEXCOORD%d_GEN_REFLECTION");
        vertex_defines.define("TCGEN_REFLECTION");
        define_coordinate();
        return;
    case TcGen::normal:
        needs_normal = true;
        define_generation("TEXCOORD%d_GEN_NORMAL");
        define_coordinate();
        return;
    case TcGen::world_position:
        define_vector("TEXCOORD%d_GEN_WORLD_POS", "t1.x = dp3({%g,%g,%g,0}, t0); t1.y = dp3({%g,%g,%g,0}, t0); t1.zw = {0,0,0,1};");
        define_coordinate();
        return;
    case TcGen::z_feather_with_scale:
        define_generation("TEXCOORD%d_GEN_Z_FEATHER_WITH_SCALE");
        define_coordinate();
        return;
    case TcGen::eye_normal:
        define_generation("TEXCOORD%d_GEN_EYE_NORMAL");
        vertex_defines.define("TRANSFORM_NORMAL_EYE");
        define_coordinate();
        return;
    case TcGen::color_map0:
        define_generation("TEXCOORD%d_GEN_COLOR");
        define_coordinate();
        input_color = true;
        return;
    case TcGen::color_map1:
        define_generation("TEXCOORD%d_GEN_ATTRIB0");
        define_coordinate();
        additional_coordinates = true;
        return;
    default:
        return;
    }
}

void RenderPassBuilder::add_tex_coord_modifiers(TexUnit& unit, std::int32_t unit_index) {
    for (std::uint32_t stage_index = 0; stage_index < unit.tc_mod_stage_count; ++stage_index) {
        auto const& stage = *unit.tc_mod_stage(static_cast<std::int32_t>(stage_index));
        auto& modifiers = environment.tex_coord_modifiers[static_cast<std::size_t>(unit_index)][stage_index];
        auto const stage_number = static_cast<std::int32_t>(stage_index);
        auto const& parameters = stage.parameters;
        auto animated = true;
        switch (stage.type) {
        case TcModType::rotate: {
            auto& parameter = modifiers.rotate;
            if (!parameter.has_name()) {
                std::array<char, 0x100> name{};
                std::snprintf(name.data(), name.size(), "TEXCOORD%d_TCMOD%d_ROTATEPARAMS", unit_index, stage_number);
                parameter.set_generated_name(name.data(), 0x2e, 2);
            }
            if (parameter.register_parameter(vertex_index, vertex_defines)) {
                parameter.values = TextureRotationParameters{.speed = static_cast<float>(engine::radians(static_cast<double>(parameters[0])))};
            }
            format_text(text, "param vec4 pTexCoord%dMod%dParam[2] = TEXCOORD%d_TCMOD%d_ROTATEPARAMS;", unit_index, stage_number, unit_index,
                        stage_number);
            tex_coord_modifier_parameters.append(text.data(), text.size());
            format_text(text, "TEXCOORD%d_MOD%d", unit_index, stage_number);
            format_text(temporary, "t0 = t1; t1.x = dp4(t0, pTexCoord%dMod%dParam[0]); t1.y = dp4(t0, pTexCoord%dMod%dParam[1]);", unit_index,
                        stage_number, unit_index, stage_number);
            vertex_defines.define_named_with_value(text, temporary);
            break;
        }
        case TcModType::scale:
            format_text(text, "TEXCOORD%d_MOD%d", unit_index, stage_number);
            format_text(temporary, "t1 = t1 * {%g,%g,0,1};", to_double(parameters[0]), to_double(parameters[1]));
            vertex_defines.define_named_with_value(text, temporary);
            animated = false;
            break;
        case TcModType::scroll:
            format_text(text, "TEXCOORD%d_MOD%d", unit_index, stage_number);
            format_text(temporary, "t0.xy = {%g,%g,0,0} * pTime.x; t0.xy = frc(t0); t1.xy = t1 + t0;", to_double(parameters[0]),
                        to_double(parameters[1]));
            vertex_defines.define_named_with_value(text, temporary);
            environment.vertex_time.register_parameter(vertex_index, vertex_defines);
            break;
        case TcModType::stretch: {
            auto& parameter = modifiers.stretch;
            if (!parameter.has_name()) {
                std::array<char, 0x100> name{};
                std::snprintf(name.data(), name.size(), "TEXCOORD%d_TCMOD%d_STRETCHPARAM", unit_index, stage_number);
                parameter.set_generated_name(name.data(), 0x2f, 1);
            }
            if (parameter.register_parameter(vertex_index, vertex_defines)) {
                parameter.values = WaveformParameters{
                    .function = stage.wave_function,
                    .base = parameters[0],
                    .amplitude = parameters[1],
                    .phase = parameters[2],
                    .frequency = parameters[3],
                };
            }
            format_text(text, "param vec4 pTexCoord%dMod%dParam = TEXCOORD%d_TCMOD%d_STRETCHPARAM;", unit_index, stage_number, unit_index,
                        stage_number);
            tex_coord_modifier_parameters.append(text.data(), text.size());
            format_text(text, "TEXCOORD%d_MOD%d", unit_index, stage_number);
            format_text(temporary, "t1.xy = t1 * pTexCoord%dMod%dParam.x + pTexCoord%dMod%dParam.y;", unit_index, stage_number, unit_index,
                        stage_number);
            vertex_defines.define_named_with_value(text, temporary);
            break;
        }
        case TcModType::transform:
            animated = false;
            if (parameters[0] != 1.0f || parameters[2] != 0.0f || parameters[3] != 0.0f || parameters[4] != 1.0f || parameters[1] != 0.0f ||
                parameters[5] != 0.0f) {
                format_text(text, "TEXCOORD%d_MOD%d", unit_index, stage_number);
                format_text(temporary, "t0.xy = t1; t0.zw = 1; t1.x = dp3(t0, {%g,%g,%g,0}); t1.y = dp3(t0, {%g,%g,%g,0});", to_double(parameters[0]),
                            to_double(parameters[1]), to_double(parameters[2]), to_double(parameters[3]), to_double(parameters[4]),
                            to_double(parameters[5]));
                vertex_defines.define_named_with_value(text, temporary);
            }
            break;
        case TcModType::turbulence:
            environment.vertex_time.register_parameter(vertex_index, vertex_defines);
            vertex_defines.define("TCMOD_TURB");
            format_text(text, "TEXCOORD%d_MOD%d", unit_index, stage_number);
            format_text(temporary, "t1.xy = computeTCModTurb(t1, tPos, {%g,%g,%g,%g});", to_double(parameters[0]), to_double(parameters[1]),
                        to_double(parameters[2]), to_double(parameters[3]));
            vertex_defines.define_named_with_value(text, temporary);
            break;
        case TcModType::dynamic_scroll: {
            auto& parameter = modifiers.dynamic_scroll;
            if (!parameter.has_name()) {
                std::array<char, 0x100> name{};
                std::snprintf(name.data(), name.size(), "TEXCOORD%d_TCMOD%d_DYNAMICSCROLL_PARAM", unit_index, stage_number);
                parameter.set_generated_name(name.data(), 0x15, 1);
            }
            if (parameter.register_parameter(vertex_index, vertex_defines)) {
                parameter.values = EntityParameterRange{.first = 0, .count = 1};
            }
            format_text(text, "param vec4 pTexCoord%dMod%dParam = TEXCOORD%d_TCMOD%d_DYNAMICSCROLL_PARAM;", unit_index, stage_number, unit_index,
                        stage_number);
            tex_coord_modifier_parameters.append(text.data(), text.size());
            format_text(text, "TEXCOORD%d_MOD%d", unit_index, stage_number);
            format_text(temporary, "t0 = pTexCoord%dMod%dParam * {%g,%g,0,0}; t1.xy = t1 + t0;", unit_index, stage_number, to_double(parameters[0]),
                        to_double(parameters[1]));
            vertex_defines.define_named_with_value(text, temporary);
            break;
        }
        case TcModType::object_scale:
        case TcModType::object_offset: {
            auto const scale = stage.type == TcModType::object_scale;
            (scale ? environment.object_scale : environment.vertex_entity_position).register_parameter(vertex_index, vertex_defines);
            format_text(text, "TEXCOORD%d_MOD%d", unit_index, stage_number);
            format_text(temporary,
                        scale ? "t0 = pObjectScale; t0.w = dp3(t0, {%g,%g,%g,0}); t0.y = dp3(t0, {%g,%g,%g,0}); t1.xy = t1 * t0.wyww; "
                              : "t0 = pEntityPos; t0.w = dp3(t0, {%g,%g,%g,0}); t0.y = dp3(t0, {%g,%g,%g,0}); t1.xy = t1 + t0.wyww; ",
                        to_double(parameters[0]), to_double(parameters[1]), to_double(parameters[2]), to_double(parameters[3]),
                        to_double(parameters[4]), to_double(parameters[5]));
            vertex_defines.define_named_with_value(text, temporary);
            animated = false;
            break;
        }
        case TcModType::clamp_s:
        case TcModType::clamp:
        case TcModType::clamp_t:
            format_text(text, "TEXCOORD%d_MOD%d", unit_index, stage_number);
            if (stage.type == TcModType::clamp_s) {
                vertex_defines.define_named_with_text(text, "t1.x = mov_sat(t1); ");
            } else if (stage.type == TcModType::clamp) {
                vertex_defines.define_named_with_text(text, "t1.xy = mov_sat(t1); ");
            } else {
                vertex_defines.define_named_with_text(text, "t1.y = mov_sat(t1); ");
            }
            animated = false;
            break;
        default:
            animated = false;
            break;
        }
        if (animated) {
            deformed = true;
            animated_tex_coords = true;
        }
    }
}

void RenderPassBuilder::add_tex_unit_fetch(TexUnit const& unit, std::int32_t unit_index) {
    format_text(text, "TEMP_TEX%d", unit_index);
    fragment_defines.define_named(text);
    std::array<char, 100> texture_name{};
    std::snprintf(texture_name.data(), texture_name.size(), "tTex%d", unit_index);
    std::array<char, 100> fetch_name{};
    std::snprintf(fetch_name.data(), fetch_name.size(), "TEX%d_FETCH_COMMAND", unit_index);
    std::array<char, 100> sampler_name{};
    std::snprintf(sampler_name.data(), sampler_name.size(), "TEXTURE%d", unit_index);
    std::array<char, 100> coordinate{};
    if (parallax_active && (unit.texture_flags & 0x100) != 0) {
        std::strcpy(coordinate.data(), "tParallaxCoord");
        ASSERT(static_cast<std::uint32_t>(unit_index) <= 3);
    } else {
        ASSERT(static_cast<std::uint32_t>(unit_index) < 4);
        std::snprintf(coordinate.data(), coordinate.size(), "iTex%d", unit_index);
    }
    std::array<char, 100> primary{};
    std::snprintf(primary.data(), primary.size(), "tex%d_primarySampler", unit_index);
    std::array<char, 100> secondary{};
    std::snprintf(secondary.data(), secondary.size(), "tex%d_secondarySampler", unit_index);
    auto primary_sampler = NO_SAMPLER;
    auto secondary_sampler = NO_SAMPLER;
    auto const instanced = pass.instance_rendering;
    switch (unit.source) {
    case TexUnitSource::material_texture:
    case TexUnitSource::map:
    case TexUnitSource::animated_map:
    case TexUnitSource::color_map:
    case TexUnitSource::cube_map:
    case TexUnitSource::texture_handle:
    case TexUnitSource::entity:
    case TexUnitSource::engine_texture:
    case TexUnitSource::engine_texture_with_files:
    case TexUnitSource::radial_falloff:
    case TexUnitSource::object_texture: {
        primary_sampler = allocate_sampler();
        auto cube = unit.source == TexUnitSource::cube_map || unit.source == TexUnitSource::engine_texture_with_files;
        if (unit.source == TexUnitSource::texture_handle) {
            auto const index = unit.source_value;
            if (index >= 0 && material->extra_texture_count() > static_cast<std::uint32_t>(index)) {
                auto const* texture = material->extra_texture(static_cast<std::size_t>(index));
                cube = texture->get() != nullptr && has_flag((*texture)->flags, TextureFlag::cube_map);
            }
        }
        if (cube) {
            format_text(text, "samplerCube %s = texture[%d];", primary.data(), primary_sampler);
            fragment_defines.define_with_value(sampler_name.data(), text);
            format_text(text, "%s = textureCube(%s, %s);", texture_name.data(), primary.data(), coordinate.data());
        } else {
            format_text(text, "sampler2D %s = texture[%d];", primary.data(), primary_sampler);
            fragment_defines.define_with_value(sampler_name.data(), text);
            if (unit.internal_format == TextureColorSpace::linear_gray) {
                format_text(text, "%s.x = texture2D(%s, %s); ", texture_name.data(), primary.data(), coordinate.data());
                text.append(texture_name.data());
                text.append(".yz=");
                text.append(texture_name.data());
                text.append(".x; ");
                text.append(texture_name.data());
                text.append(".w=1;");
            } else {
                format_text(text, "%s = texture2D(%s, %s);", texture_name.data(), primary.data(), coordinate.data());
            }
        }
        fragment_defines.define_with_value(fetch_name.data(), text);
        break;
    }
    case TexUnitSource::map_sprite_lod: {
        primary_sampler = allocate_sampler();
        format_text(text, "sampler2D %s = texture[%d];", primary.data(), primary_sampler);
        fragment_defines.define_with_value(sampler_name.data(), text);
        if (instanced) {
            attributes.flags |= ShaderFlag::faded_instances;
        } else {
            environment.fragment_sprite_lod.register_parameter(fragment_index, fragment_defines);
        }
        text.clear();
        text.append("{ vec4 t2; ");
        format_text(temporary, "t0 = %s; ", coordinate.data());
        text.append(temporary.data(), temporary.size());
        text.append(instanced ? "t0.x = t0 + iTex6.x; " : "t0.x = t0 + pSpriteLOD.x; ");
        format_text(temporary, "t1 = texture2D(%s, t0); ", primary.data());
        text.append(temporary.data(), temporary.size());
        format_text(temporary, "t0 = %s; ", coordinate.data());
        text.append(temporary.data(), temporary.size());
        text.append(instanced ? "t0.x = t0 + iTex6.y; " : "t0.x = t0 + pSpriteLOD.y; ");
        format_text(temporary, "t2 = texture2D(%s, t0); ", primary.data());
        text.append(temporary.data(), temporary.size());
        format_text(temporary, "t0.xy = iPos.xyxy * %g; ", 0.03125);
        text.append(temporary.data(), temporary.size());
        text.append("t0.x = texture2D(randomNoiseTexture, t0); ");
        text.append("t0.x = t0.x - 1.001; ");
        text.append(instanced ? "t0.y = iTex6.z; " : "t0.y = pSpriteLOD.z; ");
        text.append("t0.x = 1.002 * t0.y + t0.x; ");
        format_text(temporary, "%s = cmp(t0.x, t1, t2); ", texture_name.data());
        text.append(temporary.data(), temporary.size());
        if (unit.internal_format == TextureColorSpace::linear_gray) {
            text.append(" ");
            text.append(texture_name.data());
            text.append(".yz=");
            text.append(texture_name.data());
            text.append(".x; ");
            text.append(texture_name.data());
            text.append(".w=1;");
        }
        text.append("} ");
        fragment_defines.define_with_value(fetch_name.data(), text);
        fragment_position = true;
        random_noise = true;
        break;
    }
    case TexUnitSource::forward_tex_coord:
        text.assign(texture_name.data());
        text.append(".xyz=");
        text.append(coordinate.data());
        text.append("; ");
        text.append(texture_name.data());
        text.append(".w=1;");
        fragment_defines.define_with_value(fetch_name.data(), text);
        break;
    case TexUnitSource::water_normal_map:
        if (!water_bump_helper) {
            water_bump_helper = shared_frame_render_helper();
        }
        primary_sampler = allocate_sampler();
        format_text(text, "sampler2D %s = texture[%d];", primary.data(), primary_sampler);
        fragment_defines.define_with_value(sampler_name.data(), text);
        format_text(text, "%s = texture2D(%s, %s); ", texture_name.data(), primary.data(), coordinate.data());
        fragment_defines.define_with_value(fetch_name.data(), text);
        break;
    case TexUnitSource::entity_video: {
        primary_sampler = allocate_sampler();
        secondary_sampler = allocate_sampler();
        format_text(text, "sampler2D %s = texture[%d]; sampler2D %s = texture[%d]; ", primary.data(), primary_sampler, secondary.data(),
                    secondary_sampler);
        fragment_defines.define_with_value(sampler_name.data(), text);
        text.clear();
        text.append("{ ");
        format_text(temporary, "%s.x = texture2D(%s, %s);", texture_name.data(), primary.data(), coordinate.data());
        text.append(temporary.data(), temporary.size());
        format_text(temporary, "t0 = texture2D(%s, %s);", secondary.data(), coordinate.data());
        text.append(temporary.data(), temporary.size());
        if (RendererStaticFlags::instance().core_profile_context) {
            format_text(temporary, "%s.yz = t0.xxyy;", texture_name.data());
        } else {
            format_text(temporary, "%s.yz = t0.xxww;", texture_name.data());
        }
        text.append(temporary.data(), temporary.size());
        format_text(temporary, " %s.w = 1; ", texture_name.data());
        text.append(temporary.data(), temporary.size());
        format_text(temporary,
                    " t0.r = tTex%d.r - 0.0625; t0.r = 1.1643 * t0.r; t0.gb = tTex%d - 0.5; tTex%d.r = 1.5958 * t0.b + t0.r; t1.r = -0.39173 * t0.g "
                    "+ t0.r; tTex%d.g = -0.8129 * t0.b + t1.r; tTex%d.b = 2.017 * t0.g + t0.r; tTex%d.a = 1; ",
                    unit_index, unit_index, unit_index, unit_index, unit_index, unit_index);
        text.append(temporary.data(), temporary.size());
        if (linear) {
            format_text(temporary, " %s.rgb = %s * %s; ", texture_name.data(), texture_name.data(), texture_name.data());
            text.append(temporary.data(), temporary.size());
        }
        text.append("} ");
        fragment_defines.define_with_value(fetch_name.data(), text);
        break;
    }
    case TexUnitSource::screen_depth:
        primary_sampler = allocate_sampler();
        screen_depth_sampler = primary_sampler;
        format_text(text, "t0.xy = iPos.xyxy * pWinToScreenTexCoords.xyxy + pWinToScreenTexCoords.zwzw; %s = texture2D(%s, t0);",
                    texture_name.data(), "screenDepthTexture");
        fragment_defines.define_with_value(fetch_name.data(), text);
        screen_depth = true;
        fragment_position = true;
        break;
    default:
        text.assign(texture_name.data());
        text.append("=0;");
        fragment_defines.define_with_value(fetch_name.data(), text);
        break;
    }
    primary_samplers[static_cast<std::size_t>(unit_index)] = primary_sampler;
    secondary_samplers[static_cast<std::size_t>(unit_index)] = secondary_sampler;
}

void RenderPassBuilder::add_light_samplers() {
    if (spot_cookie) {
        spot_cookie_sampler = used_samplers[5] == 0 ? 5 : 10;
        used_samplers[5] = used_samplers[5] != 0 ? used_samplers[5] : 1;
        format_text(text, "%d", spot_cookie_sampler);
        fragment_defines.define_with_value("TEXSAMPLER_SPOT_COOKIE", text);
    }
    if (spot_shadow) {
        spot_shadow_sampler = used_samplers[6] == 0 ? 6 : 9;
        used_samplers[6] = used_samplers[6] != 0 ? used_samplers[6] : 1;
        format_text(text, "%d", spot_shadow_sampler);
        fragment_defines.define_with_value("TEXSAMPLER_SPOT_SHADOW_DEPTH", text);
    }
}

void RenderPassBuilder::add_engine_samplers() {
    if (random_noise) {
        auto& texture = pass.add_texture(RANDOM_NOISE_SAMPLER);
        texture.type = TextureBindingType::texture;
        assign_texture(texture, random_noise_texture());
        format_text(text, "sampler2D levelZero randomNoiseTexture = texture[%d];", RANDOM_NOISE_SAMPLER);
        fragment_defines.define_with_value("RANDOM_NOISE_TEXTURE", text);
    }
    if (screen_depth_sampler != NO_SAMPLER) {
        format_text(text, "sampler2D levelZero screenDepthTexture = texture[%d];", screen_depth_sampler);
        fragment_defines.define_with_value("SCREEN_DEPTH_TEXTURE", text);
        pass.add_texture(screen_depth_sampler).set_engine_texture(universal_program.sort_order == SortOrder::fake_water ? 7 : 6);
    }
}

void RenderPassBuilder::add_shader_core() {
    physically_based = (program.extended_options & 0x40) != 0;
    if (core == nullptr) {
        text.clear();
        fragment_defines.define_with_value("SHADER_CORE_PROGRAM_INSTRUCTIONS", text);
        return;
    }
    if (!core->writes_metallic &&!has_flag(program.options, ShaderProgramOption::pbr_metallic_workflow)) {
        specular_energy_conservation = has_flag(program.options, ShaderProgramOption::specular_energy_conservation);
    } else {
        metallic_workflow = true;
    }
    ShaderCoreSetup core_setup;
    text.clear();
    text.append("{ ");
    for (std::size_t temporary_index = 0; temporary_index < core->used_temporaries.size(); ++temporary_index) {
        if (core->used_temporaries[temporary_index] == 0) {
            continue;
        }
        std::array<char, 200> name{};
        std::snprintf(name.data(), name.size(), "tUserTemp%d", static_cast<std::int32_t>(temporary_index));
        text.append("vec4 ");
        text.append(name.data());
        text.append("; ");
    }
    if (core->writes_metallic || core->writes_smoothness || core->writes_roughness) {
        core_setup.met_smooth_roughness_out_register.assign("tMetSmoothRoughnessOut");
        text.append("vec4 ");
        text.append(core_setup.met_smooth_roughness_out_register);
        text.append("; ");
    }
    auto const& components = core->written_result_components;
    if (!components[0] && !components[1] && !components[2] && !components[3]) {
        core_setup.color_input_register.assign("tPrev");
    } else {
        core_setup.color_input_register.assign("tColorInputBackup");
        text.append("vec4 ");
        text.append(core_setup.color_input_register);
        text.append(" = tPrev; ");
    }
    if (core->writes_emission) {
        fragment_defines.define("NEEDS_TEMISSION");
    }
    for (std::size_t color = 0; color < core->used_entity_colors.size(); ++color) {
        if (core->used_entity_colors[color] == 0) {
            continue;
        }
        add_entity_color_parameter(fragment_index, fragment_defines, environment.entity_colors[color],
                                   environment.entity_colors_linear_rgb_to_gamma[color], environment.linear_entity_colors[color],
                                   static_cast<std::int32_t>(color), true);
    }
    auto const& instructions = core->instructions;
    for (auto const& instruction : instructions) {
        auto const& arguments = *instruction->arguments;
        if (!instruction->writes_used_output()) {
            continue;
        }
        auto const type = instruction->type;
        instruction->write_output(core_setup, text);
        char const* function = nullptr;
        switch (type) {
        case ShaderCoreInstructionType::move:
            break;
        case ShaderCoreInstructionType::multiply_add:
            function = "mad(";
            break;
        case ShaderCoreInstructionType::linear_interpolation:
            function = "lrp(";
            break;
        case ShaderCoreInstructionType::add:
            function = "add(";
            break;
        case ShaderCoreInstructionType::subtract:
            function = "sub(";
            break;
        case ShaderCoreInstructionType::multiply:
            function = "mul(";
            break;
        case ShaderCoreInstructionType::minimum:
            function = "min(";
            break;
        case ShaderCoreInstructionType::maximum:
            function = "max(";
            break;
        case ShaderCoreInstructionType::reciprocal_square_root:
            function = "rsq(";
            break;
        case ShaderCoreInstructionType::saturate:
            function = "mov_sat(";
            break;
        case ShaderCoreInstructionType::dot_product:
            function = "dp3(";
            break;
        case ShaderCoreInstructionType::power:
            function = "pow(";
            break;
        default:
            Tools::intern_error("createRenderProgram: unknown instruction");
        }
        if (function != nullptr) {
            text.append(function);
        }
        for (std::size_t argument = 0; argument < arguments.size(); ++argument) {
            arguments[argument]->write(core_setup, text);
            if (argument < arguments.size() - 1) {
                text.append(", ");
            }
        }
        if (function != nullptr) {
            text.push_back(')');
        }
        text.append("; ");
        auto const output = instruction->output_type;
        auto const& register_name = core_setup.met_smooth_roughness_out_register;
        if (output == ShaderCoreRegisterType::roughness || output == ShaderCoreRegisterType::smoothness) {
            text.append(output == ShaderCoreRegisterType::roughness ? "tWorkflow.w = sub_sat(1," : "tWorkflow.w = mov_sat(");
            text.append(register_name);
            text.append(".x); ");
            if (!physically_based) {
                text.append("tWorkflow.w = tWorkflow.w * tWorkflow.w; ");
            }
        } else if (output == ShaderCoreRegisterType::metallic) {
            text.append("tAmbMetSpecexp.y = mov_sat(");
            text.append(register_name);
            text.append(".x); ");
        }
    }
    text.push_back('}');
    fragment_defines.define_with_value("SHADER_CORE_PROGRAM_INSTRUCTIONS", text);
}

void RenderPassBuilder::add_alpha_test() {
    if (!setup.alpha_test) {
        return;
    }
    auto const reference = setup.alpha_reference;
    if (alpha_texture_unit != -1 && reference == 0.5f &&
        (alpha_texture_modulated == 0 || (program.alpha_source == AlphaSource::constant && program.alpha_parameters.x == 1.0f))) {
        format_text(text, "t0.w = tTex%d.w - 0.5; ", alpha_texture_unit);
        text.append("tAmbMetSpecexp.w = min(tAmbMetSpecexp.w, t0.w); kill(tAmbMetSpecexp.w); ");
        fragment_defines.define_with_value("EARLY_ALPHA_TEST_FROM_TEX", text);
    }
    if (reference == 0.5f) {
        text.assign("t0.w = tPrev.w - 0.5; ");
    } else {
        format_text(text, "t0.w = tPrev.w - %g; ", to_double(reference));
    }
    text.append("tAmbMetSpecexp.w = min(tAmbMetSpecexp.w, t0.w); kill(tAmbMetSpecexp.w); ");
    fragment_defines.define_with_value("ALPHATEST", text);
    if (options.depth_pass && animated_tex_coords) {
        attributes.deformed = true;
    }
}

void RenderPassBuilder::add_lighting_preparation() {
    if (metallic_workflow) {
        fragment_defines.define("METALLIC_WORKFLOW");
    }
    text.clear();
    auto const without_emission = !core->writes_emission;
    if (core->writes_ambient) {
        fragment_defines.define("NO_SHADOW_DIFFUSE_AMBIENT_HACK");
    }
    text.append((program.extended_options & 0x800) != 0 ? "tPrev.rgb = mov_sat(tPrev); " : "tPrev = mov_sat(tPrev); ");
    auto const keeps_emission = !(setup.add_light_pass || without_emission);
    if (!(setup.depth_pass || linear || setup.shadow_map_pass)) {
        text.append("tPrev.r = pow(tPrev.r, 2.2); tPrev.g = pow(tPrev.g, 2.2); tPrev.b = pow(tPrev.b, 2.2); ");
        if (!metallic_workflow) {
            text.append(
                "tWorkflow.rgb = mov_sat(tWorkflow); tWorkflow.r = pow(tWorkflow.r, 2.2); tWorkflow.g = pow(tWorkflow.g, 2.2); tWorkflow.b = "
                "pow(tWorkflow.b, 2.2); ");
        }
        if (keeps_emission) {
            text.append(
                "tEmission.rgb = mov_sat(tEmission); tEmission.r = pow(tEmission.r, 2.2); tEmission.g = pow(tEmission.g, 2.2); tEmission.b = "
                "pow(tEmission.b, 2.2); ");
        }
    }
    if (specular_energy_conservation) {
        text.append("t0.x = max(tWorkflow.x, tWorkflow.y); ");
        text.append("t0.x = max(tWorkflow.z, t0.x); ");
        text.append("tPrev.xyz = -t0.x * tPrev + tPrev; ");
    } else if (physically_based) {
        if (metallic_workflow) {
            text.append("tWorkflow.rgb = lerp(0.04, tPrev, tAmbMetSpecexp.y); ");
            text.append("tPrev.rgb = lerp(tPrev, 0, tAmbMetSpecexp.y); ");
        } else {
            text.append("tWorkflow.w = tWorkflow.x + tWorkflow.y; ");
            text.append("tWorkflow.w = tWorkflow.w + tWorkflow.z; ");
            text.append("tWorkflow.w = mul_sat(tWorkflow.w, 0.33333); ");
            text.append("tWorkflow.w = pow(tWorkflow.w, 0.5); ");
            text.append("tWorkflow.xyz = 0.04; ");
            text.append("tPrev.xyz = -tWorkflow * tPrev + tPrev; ");
        }
    } else if (metallic_workflow) {
        text.append("{ vec4 t2; ");
        text.append("t1.xyz = tWorkflow.w * 0.45; ");
        text.append("t2.xyz = tWorkflow.w * tPrev; ");
        text.append("tWorkflow.xyz = lerp(t1, t2, tAmbMetSpecexp.y); ");
        text.append("} ");
    }
    if (!text.empty()) {
        fragment_defines.define_with_value("SHADER_CORE_PROGRAM_INSTRUCTIONS_PRE_LIGHTING", text);
    }
    text.clear();
    if (!(setup.depth_pass || setup.deferred_pass || setup.shadow_map_pass || !keeps_emission)) {
        text.append("tPrev.rgb = add(tPrev, tEmission); ");
    }
    if (!text.empty()) {
        fragment_defines.define_with_value("SHADER_CORE_PROGRAM_INSTRUCTIONS_FINAL", text);
    }
}

void RenderPassBuilder::set_color_targets() {
    if (setup.deferred_pass) {
        pass.color_attachment_count = 5;
        return;
    }
    pass.color_attachment_count = 1;
    auto& mask = pass.color_masks[0];
    if (setup.depth_pass) {
        mask &= ~ALL_COLOR_CHANNELS;
        return;
    }
    if (setup.refraction_mark_pass) {
        mask &= ~(ColorChannelMask::red | ColorChannelMask::green | ColorChannelMask::blue);
        mask |= ColorChannelMask::alpha;
        return;
    }
    auto const channels = program.color_write_mask;
    mask = (mask & ~ALL_COLOR_CHANNELS) | (channels & ALL_COLOR_CHANNELS);
    if (options.diffuse_decal) {
        mask &= ~ColorChannelMask::alpha;
    }
}

void RenderPassBuilder::add_reflection_mask(char const* instanced_mask, char const* global_mask, char const* sun_mask, bool global) {
    if (mask_sun) {
        if (global) {
            text.append(sun_mask);
        }
        return;
    }
    if (global) {
        text.append(pass.instance_rendering ? instanced_mask : global_mask);
    }
}

void RenderPassBuilder::add_reflection_fade() {
    if ((program.extended_options & 0x400) == 0) {
        return;
    }
    format_text(temporary, "t1.w = mul_sat(tPrev.w, %g); ", 50.0);
    text.append(temporary.data(), temporary.size());
    text.append("t0 = mul(t1.w, t0); ");
}

void RenderPassBuilder::add_reflection_core(bool global) {
    auto const transparency = program.transparency_mode == TransparencyMode::transparency;
    auto blend_reflection = [&] {
        text.append("t2.xyz = t0 * tReflect; ");
        text.append("tPrev.xyz = t1 * tPrev + t2; ");
        text.append("tPrev.w = -t0.w * tPrev.w + tPrev.w; ");
        text.append("tPrev.w = tPrev.w + t0.w; ");
    };
    auto add_reflection_to_color = [&] {
        text.append("tPrev.xyz = -t0 * tPrev + tPrev; ");
        text.append("tPrev.xyz = t0 * tReflect + tPrev; ");
    };
    text.append("{ vec4 t2; ");
    if (physically_based) {
        text.append("t0.x = tReflect.w; ");
        text.append("t0.y = tWorkflow.w; ");
        if (RendererStaticFlags::instance().core_profile_context) {
            text.append("t0.xy = texture2D(brdfLUTTexture, t0); ");
        } else {
            text.append("t0.xa = texture2D(brdfLUTTexture, t0); ");
            text.append("t0.y = t0.a;\n");
        }
        text.append("t0.xyz = tWorkflow * t0.x + t0.y; ");
        add_reflection_mask("t0.xyz = t0 * iTex6.w; ", "t0.xyz = t0 * pGlobalAmbientMask.x; ", "t0.xyz = t0 * iTex2.w; ", global);
        if (setup.reflection_in_light_pass) {
        } else if (setup.deferred_pass) {
            text.append("tEmission.xyz = tReflect * t0 + tEmission; ");
        } else if (transparency) {
            text.append("t1.x = sub_sat(1, tReflect.w); ");
            text.append("t0.w = t1.x * t1.x; ");
            text.append("t0.w = t0.w * t0.w; ");
            text.append("t0.w = t0.w * t1.x; ");
            add_reflection_fade();
            text.append("t1.xyz = -tPrev.w * t0 + tPrev.w; ");
            blend_reflection();
        } else {
            add_reflection_to_color();
        }
    } else if (metallic_workflow) {
        text.append("t0.x = sub_sat(1, tReflect.w); ");
        text.append("t0.w = t0.x * t0.x; ");
        text.append("t0.w = t0.w * t0.w; ");
        text.append("t0.w = t0.w * t0.x; ");
        text.append("t1.x = pow(tWorkflow.w, 1.6); ");
        text.append("t1.x = max(t1.x, 0.01); ");
        text.append("t1.x = sub_sat(t1.x, 0.04); ");
        text.append("t1.y = 0.04 * t1.x; ");
        text.append("t1.x = mad_sat(t0.w, t1.x, t1.y); ");
        text.append(setup.blended ? "t0.xyz = lerp(1, tOrgPrev, tAmbMetSpecexp.y); " : "t0.xyz = lerp(1, tPrev, tAmbMetSpecexp.y); ");
        text.append("t2.xyz = lerp(t0, 1, t0.w); ");
        text.append("t0.xyz = t2; ");
        text.append("t2.w = lerp(t1.x, 1, tAmbMetSpecexp.y); ");
        add_reflection_mask("t2.w = t2.w * iTex6.w; ", "t2.w = t2.w * pGlobalAmbientMask.x; ", "t2.w = t2.w * iTex2.w; ", global);
        text.append("t0.xyz = t0 * t2.w; ");
        add_reflection_fade();
        if (setup.reflection_in_light_pass) {
            text.append("tPrev.xyz = -t0 * tPrev + tPrev; ");
        } else if (setup.deferred_pass) {
            text.append("tPrev.xyz = -t0 * tPrev + tPrev; ");
            text.append("tEmission.xyz = t0 * tReflect + tEmission; ");
        } else if (transparency) {
            text.append("t1.xyz = -t0 * tPrev.w + tPrev.w; ");
            blend_reflection();
        } else {
            add_reflection_to_color();
        }
    } else {
        auto const variable = program.fresnel_variable;
        auto const constant = program.fresnel_constant;
        text.append("t0.x = sub_sat(1, tReflect.w); ");
        auto const base = unit_clamped(constant);
        auto const remaining = 1.0f - base;
        auto const scaled = unit_clamped(variable);
        auto const scale = remaining < scaled ? remaining : scaled;
        format_text(temporary, "t0.w = mad_sat(t0.x, %g, %g); ", to_double(scale), to_double(base));
        text.append(temporary.data(), temporary.size());
        text.append("t0.w = t0.w * t0.w; ");
        text.append("t2.w = t0.w; ");
        add_reflection_mask("t2.w = t2.w * iTex6.w; ", "t2.w = t2.w * pGlobalAmbientMask.x; ", "t2.w = t2.w * iTex2.w; ", global);
        if (has_flag(program.options, ShaderProgramOption::reflection_affected_by_specular)) {
            format_text(temporary, "t0.xyz = t2.w * tWorkflow; ");
            text.append(temporary.data(), temporary.size());
        } else {
            text.append("t0.xyz = t2.w; ");
        }
        add_reflection_fade();
        if (setup.reflection_in_light_pass) {
            text.append("tPrev.xyz = -t0 * tPrev + tPrev; ");
        } else if (setup.deferred_pass) {
            text.append("tPrev.xyz = -t0 * tPrev + tPrev; ");
            text.append("tEmission.xyz = t0 * tReflect + tEmission; ");
        } else if (transparency) {
            text.append("t1.xyz = -t0 * tPrev.w + tPrev.w; ");
            blend_reflection();
        } else {
            add_reflection_to_color();
        }
    }
    text.append("} ");
    fragment_defines.define_with_value("REFLECTION_CORE", text);
}

void RenderPassBuilder::add_reflection_texture(bool global, std::vector<FilePath> const& paths, TextureFlag load_flags) {
    auto sampler = GLOBAL_REFLECTION_SAMPLER;
    if (!global) {
        sampler = used_samplers[4] == 0 ? 4 : GLOBAL_REFLECTION_SAMPLER;
        used_samplers[4] = used_samplers[4] != 0 ? used_samplers[4] : 1;
    }
    auto& texture = pass.add_texture(sampler);
    if (global) {
        texture.type = TextureBindingType::texture;
        auto const helper = shared_reflection_cube_map_helper();
        texture.secondary_texture = helper;
        texture.texture = helper->cube_map;
    } else {
        auto const flags = load_flags | TextureFlag::srgb;
        texture.load(job, true, paths, &flags, PixelFormat::rgbx8, false, false, 0.0f);
    }
    format_text(text, "samplerCube reflectTexture = texture[%d];", sampler);
    fragment_defines.define_with_value("REFLECT_TEXTURE", text);
    if (!physically_based) {
        return;
    }
    auto& lookup = pass.add_texture(BRDF_LOOKUP_SAMPLER);
    lookup.type = TextureBindingType::texture;
    auto const helper = shared_reflection_cube_map_helper();
    lookup.secondary_texture = helper;
    lookup.texture = helper->brdf_lookup_texture;
    format_text(text, "sampler2D levelZero brdfLUTTexture = texture[%d];", BRDF_LOOKUP_SAMPLER);
    fragment_defines.define_with_value("BRDF_LUT_TEXTURE", text);
}

void RenderPassBuilder::add_reflection() {
    if (!setup.reflection) {
        return;
    }
    vertex_defines.define("NEEDS_REFLECTION_COORD");
    fragment_defines.define("NEEDS_REFLECTION_COORD");
    if (!setup.reflection_skips_coat_normal && program.color_source == ColorSource::bump_lighting) {
        fragment_defines.define("BUMP_COAT_REFLECTION_INPUT_NORMAL");
    }
    auto const& faces = program.reflection_cube_map_faces;
    auto const global = faces[0].text.empty();
    std::size_t path_count = 0;
    TextureFlag load_flags = {};
    if (!global) {
        load_flags = TextureFlag::no_resize;
        if (faces[1].text.empty()) {
            reflection_faces[0] = faces[0];
            path_count = 1;
        } else {
            for (std::size_t face = 0; face < faces.size(); ++face) {
                reflection_faces[face] = faces[face];
            }
            path_count = faces.size();
        }
    }
    text.clear();
    add_reflection_core(global);
    std::vector<FilePath> paths;
    if (!global) {
        load_flags = load_flags | TextureFlag::no_compress;
        paths.resize(path_count);
        for (std::size_t face = 0; face < path_count; ++face) {
            paths[face] = reflection_faces[face];
        }
    }
    add_reflection_texture(global, paths, load_flags);
    needs_normal = true;
    if (setup.add_light_pass) {
        text.assign("tReflect.xyz = 0; ");
    } else {
        text.assign("{ ");
        text.append("t0.xyz = tReflect; ");
        if (physically_based) {
            text.append("t0.w = sub_sat(1, tWorkflow.w); ");
        } else {
            text.append("t0.w = pow(tWorkflow.w, 0.5); ");
            text.append("t0.w = sub_sat(1, t0.w); ");
        }
        text.append("t0.w = t0.w * t0.w; ");
        text.append("t0.w = t0.w * pGlobalAmbientMask.y; ");
        text.append("t0.w = max(t0.w, 1); ");
        text.append("t0.w = lg2(t0.w); ");
        text.append("t0.w = min(t0.w, pGlobalAmbientMask.z); ");
        if ((program.extended_options & 0x200) != 0) {
            text.append("t1 = t0; ");
            text.append("t0.x = -t1.x; t0.y = -t1.z; t0.z = -t1.y; ");
        }
        text.append("tReflect.xyz = textureCubeLOD(reflectTexture, t0); ");
        text.append("} ");
    }
    fragment_defines.define_with_value("REFLECT_TEX_FETCH_COMMAND", text);
}

void RenderPassBuilder::add_motion_vectors_and_deferred() {
    motion_vectors = motion_vectors_supported();
    auto const flags = attributes.flags;
    motion_vector_mode = MotionVectorMode::suppressed;
    motion_stencil = false;
    motion_stencil_fallback = true;
    if (motion_vectors && !deformed && !has_flag(flags, ShaderFlag::no_motion_vectors)) {
        motion_vector_mode = MotionVectorMode::standard;
        motion_stencil_fallback = false;
        if (!pass.instance_rendering && !has_flag(flags, ShaderFlag::static_object)) {
            motion_stencil = !has_flag(flags, ShaderFlag::no_motion_stencil);
            motion_vector_mode = motion_stencil ? MotionVectorMode::computed : MotionVectorMode::standard;
        }
    }
    if (setup.deferred_pass) {
        vertex_defines.define("DEFERRED");
        fragment_defines.define("DEFERRED");
        auto const format = RenderOptions::instance().deferred_normal_format;
        auto factor = 1.0f;
        if (format == PixelFormat::rgba8) {
            factor = 0.0039999997f;
        } else if (format == PixelFormat::rgb10a2) {
            factor = 0.33666667f;
        } else if (format != PixelFormat::rgba16_float) {
            ASSERT(!"Unsupported deferred normal format");
        }
        std::string normal_alpha;
        auto const bits = ((program.extended_options >> 2) & 2) | ((program.extended_options & 0x40) >> 6);
        if (bits != 0) {
            format_text(normal_alpha, "tNormal.w = %g; ", to_double(factor * static_cast<float>(static_cast<std::int32_t>(bits))));
        } else {
            normal_alpha.assign("tNormal.w = 0; ");
        }
        fragment_defines.define_with_value("FIX_AND_ENCODE_NORMAL_ALPHA_BITS", normal_alpha);
        auto define_buffer = [&](char const* name, std::int32_t buffer) {
            std::array<char, 0x100> value{};
            std::snprintf(value.data(), value.size(), "%d", buffer);
            fragment_defines.define_with_text(name, value.data());
        };
        define_buffer("DEFERRED_NORMAL_BUF", 2);
        define_buffer("DEFERRED_SPECULAR_BUF", 3);
        define_buffer("DEFERRED_DIFAMB_BUF", 0);
        define_buffer("DEFERRED_EMISSION_BUF", 1);
        if (motion_vectors) {
            define_buffer("DEFERRED_MOTIONVEC_BUF", 4);
            if (motion_vector_mode == MotionVectorMode::computed) {
                vertex_defines.define("COMPUTE_MOTION_VECTORS");
                fragment_defines.define("COMPUTE_MOTION_VECTORS");
                if (!positions_in_world) {
                    environment.vertex_previous_frame_view_projection_matrix.register_parameter(vertex_index, vertex_defines);
                }
            } else if (motion_vector_mode == MotionVectorMode::suppressed) {
                fragment_defines.define("NO_MOTION_VECTORS_TO_PREVENT_GHOSTING");
            }
        }
    }
    if (pass.instance_rendering) {
        vertex_defines.define("DEFORMVERTICES_INSTANCED_RENDERING");
        fragment_defines.define("INSTANCED_RENDERING");
    }
}

void RenderPassBuilder::add_vertex_input(std::int8_t& array, std::int32_t& next, char const* name) {
    attributes.allocate(array);
    attribute_arrays[static_cast<std::size_t>(next)] = array;
    format_text(text, "vertex.attrib[%d]", next);
    vertex_defines.define_with_value(name, text);
    ++next;
}

void RenderPassBuilder::add_vertex_inputs() {
    attribute_arrays[0] = attributes.position;
    std::int32_t next = 3;
    if (!(setup.simple_depth_vertex || setup.simple_shadow_vertex)) {
        if (needs_normal) {
            vertex_defines.define("INPUT_NORMAL");
            if (has_flag(attributes.flags, ShaderFlag::scaled) || options.skinning) {
                vertex_defines.define("NORMALIZE");
            }
            attributes.allocate(attributes.normal);
            attribute_arrays[1] = attributes.normal;
        }
        if (input_color) {
            vertex_defines.define("INPUT_COLOR");
            attributes.allocate(attributes.color);
            attribute_arrays[2] = attributes.color;
        }
        if (first_coordinates) {
            add_vertex_input(attributes.first_tex_coord, next, "INPUT_TEXCOORDS_UV1");
        }
        if (second_coordinates) {
            add_vertex_input(attributes.second_tex_coord, next, "INPUT_TEXCOORDS_UV2");
        }
        if (third_coordinates) {
            add_vertex_input(attributes.third_tex_coord, next, "INPUT_TEXCOORDS_UV3");
        }
        if (fourth_coordinates) {
            add_vertex_input(attributes.fourth_tex_coord, next, "INPUT_TEXCOORDS_UV4");
        }
        if (additional_coordinates) {
            add_vertex_input(attributes.additional_coord, next, "INPUT_ADDITIONAL_COORD");
        }
        if (needs_tangent) {
            add_vertex_input(attributes.tangent, next, "INPUT_TANGENT");
        }
        if (needs_bitangent) {
            add_vertex_input(attributes.bitangent, next, "INPUT_BITANGENT");
        }
        if (autosprite2) {
            add_vertex_input(attributes.autosprite_major_axis, next, "INPUT_AUTOSPRITE2_ENCODED_MAJORAXIS");
            add_vertex_input(attributes.autosprite_minor_axis, next, "INPUT_AUTOSPRITE2_ENCODED_MINORAXIS");
            if (program.color_source == ColorSource::bump_lighting) {
                add_vertex_input(attributes.autosprite_tangent_factors, next, "INPUT_AUTOSPRITE2_TANGENT_BITANGENT_FACTORS");
            }
        }
        if (autosprite3) {
            add_vertex_input(attributes.autosprite_extra, next, "INPUT_AUTOSPRITE3_EXTRA");
        }
        if (options.skinning) {
            add_vertex_input(attributes.skinning_weights, next, "INPUT_SKINNING_WEIGHTS");
        }
    }
    std::array<std::int8_t, INSTANCED_DRAW_ATTRIBUTES> instance_arrays{-1, -1, -1, -1, -1, -1};
    if (pass.instance_rendering) {
        for (std::int32_t attribute = 0; attribute < INSTANCED_DRAW_ATTRIBUTES; ++attribute) {
            if (next + attribute == VERTEX_ATTRIBUTE_SLOTS) {
                throw std::runtime_error("Too many vertex attrib arrays required");
            }
            format_text(text, "vertex.attrib[%d]", next + attribute);
            temporary = "INPUT_INSTANCED_DRAW_ATTRIB" + std::to_string(attribute);
            vertex_defines.define_named_with_value(temporary, text);
            simple_vertex_defines.define_named_with_value(temporary, text);
            instance_arrays[static_cast<std::size_t>(attribute)] = static_cast<std::int8_t>(next + attribute);
        }
    }
    pass.vertex_attribute_arrays = attribute_arrays;
    pass.instance_attribute_arrays = instance_arrays;
}

void RenderPassBuilder::add_light_type() {
    switch (pass_index) {
    case RenderPassKind::point_spot_light:
        pass.light_type = program.color_source == ColorSource::constant_lighting || program.color_source == ColorSource::standard_lighting ? PassLightType::three_lights : PassLightType::light;
        pass_flags |= RenderTargetAttachmentBit::point_light;
        state_flags |= RenderTargetAttachmentBit::point_light;
        return;
    case RenderPassKind::spot_shadow_light:
        pass.light_type = PassLightType::spot_shadow_light;
        pass_flags |= RenderTargetAttachmentBit::spot_shadow_light;
        state_flags |= RenderTargetAttachmentBit::spot_shadow_light;
        return;
    case RenderPassKind::spot_cookie_light:
        pass.light_type = PassLightType::spot_cookie_light;
        pass_flags |= RenderTargetAttachmentBit::spot_cookie_light;
        state_flags |= RenderTargetAttachmentBit::spot_cookie_light;
        return;
    case RenderPassKind::spot_shadow_cookie_light:
        pass.light_type = PassLightType::spot_shadow_cookie_light;
        pass_flags |= RenderTargetAttachmentBit::spot_shadow_cookie_light;
        state_flags |= RenderTargetAttachmentBit::spot_shadow_cookie_light;
        return;
    default:
        return;
    }
}

void RenderPassBuilder::set_pass_state() {
    if (has_flag(program.options, ShaderProgramOption::polygon_offset)) {
        pass.polygon_offset = true;
    }
    if ((program.extended_options & 0x4) != 0) {
        pass.disable_culling = true;
        vertex_defines.define("DOUBLE_SIDED");
        needs_normal = true;
    } else if (has_flag(program.options, ShaderProgramOption::double_sided)) {
        pass.disable_culling = true;
    }
    auto const program_options = program.options;
    auto depth_write_disabled = true;
    if (!(setup.add_light_pass || has_flag(program_options, ShaderProgramOption::no_depth_write) || setup.deferred_pass ||
          (setup.depth_only && !options.depth_pass))) {
        auto const order = universal_program.sort_order;
        if (order == SortOrder::fake_water) {
            depth_write_disabled = pass_index == RenderPassKind::refraction_mark;
        } else if (order == SortOrder::sort) {
            depth_write_disabled = !options.depth_pass || pass_index > RenderPassKind::shadow_map;
        } else {
            depth_write_disabled = order == SortOrder::sort_without_depth_write;
        }
    }
    if (depth_write_disabled) {
        pass.disable_depth_writes = true;
    }
    auto const depth_only_variant = setup.shadow_map_pass || setup.depth_pass;
    if (depth_only_variant || setup.refraction_mark_pass) {
        pass.depth_compare = depth_only_variant ? CompareFunction::less : CompareFunction::less_equal;
    } else if (setup.deferred_pass && !has_flag(program_options, ShaderProgramOption::deferred_uses_program_depth_function)) {
        pass.depth_compare = CompareFunction::equal;
    } else {
        pass.depth_compare = program.depth_function;
    }
    if (setup.additive_light) {
        pass.blend = true;
        if (setup.blended) {
            pass.source_blend = setup.source_factor;
            pass.destination_blend = BlendFactor::one;
        } else {
            pass.source_blend = BlendFactor::one;
            pass.destination_blend = BlendFactor::one;
        }
    } else if (setup.blended && !setup.depth_pass && !setup.shadow_map_pass) {
        pass.blend = true;
        pass.source_blend = setup.source_factor;
        pass.destination_blend = setup.destination_factor;
    }
    if (pass.blend && pass.source_blend == BlendFactor::one && pass.destination_blend == BlendFactor::one) {
        fragment_defines.define("BLEND_ADD_HINT");
    }
    if (program.transparency_mode == TransparencyMode::transparency) {
        fragment_defines.define(setup.reflection ? "PREMULTIPLY_ALPHA_FOG" : "PREMULTIPLY_ALPHA");
    }
}

void RenderPassBuilder::set_material_colors() {
    auto const simple = setup.simple_depth_fragment || setup.simple_depth_vertex || setup.simple_shadow_vertex || setup.simple_shadow_fragment;
    auto const lighting = material_lighting && !simple;
    auto const specular = material_specular && !simple;
    if (!lighting && !specular) {
        return;
    }
    pass.light = lighting;
    pass.sun_light = specular;
    auto const program_options = program.options;
    Vector3<float> linear_diffuse;
    Vector3<float> diffuse;
    if (has_flag(program_options, ShaderProgramOption::diffuse)) {
        diffuse = program.diffuse_color;
        linear_diffuse.x = srgb_to_linear(diffuse.x);
        linear_diffuse.y = srgb_to_linear(diffuse.y);
        linear_diffuse.z = srgb_to_linear(diffuse.z);
    } else {
        PackedColor const color{.channels = material->color};
        color.linear_rgb_fractions(linear_diffuse);
        diffuse.x = static_cast<float>(color.channels & 0xff) / 255.0f;
        diffuse.y = static_cast<float>((color.channels >> 8) & 0xff) / 255.0f;
        diffuse.z = static_cast<float>((color.channels >> 16) & 0xff) / 255.0f;
    }
    if (metallic_workflow) {
        auto const metallic = program.metallic;
        auto const smoothness = 1.0f - program.roughness;
        set_light_color(pass.light_parameters, DIFFUSE_LIGHT_PARAMETER, linear ? linear_diffuse : diffuse);
        set_light_color(pass.light_parameters, SPECULAR_LIGHT_PARAMETER, {.x = metallic, .y = 0, .z = 0});
        pass.light_parameters[SHININESS_LIGHT_PARAMETER] = smoothness;
        return;
    }
    Vector3<float> linear_specular;
    Vector3<float> specular_color;
    if (has_flag(program_options, ShaderProgramOption::specular)) {
        specular_color = program.specular_color;
        linear_specular.x = srgb_to_linear(specular_color.x);
        linear_specular.y = srgb_to_linear(specular_color.y);
        linear_specular.z = srgb_to_linear(specular_color.z);
    } else if (((material->flags >> 16) & 3) == 0) {
        PackedColor const color{.channels = material->specular_color()};
        color.linear_rgb_fractions(linear_specular);
        specular_color.x = static_cast<float>(color.channels & 0xff) / 255.0f;
        specular_color.y = static_cast<float>((color.channels >> 8) & 0xff) / 255.0f;
        specular_color.z = static_cast<float>((color.channels >> 16) & 0xff) / 255.0f;
    }
    std::int32_t exponent = 0;
    if (has_flag(program_options, ShaderProgramOption::shininess)) {
        auto const shininess = program.shininess;
        auto const rounding = !(shininess >= 0.0f) ? -0.49999988f : 0.5f;
        auto const rounded = static_cast<std::int32_t>(shininess + rounding);
        auto const limited = rounded < 0x80 ? rounded : 0x80;
        exponent = limited > 0 ? limited : 0;
    } else if (((material->flags >> 16) & 3) == 0) {
        auto const shininess = material->shininess();
        auto const limited = shininess < 0x80 ? shininess : 0x80;
        exponent = shininess == 0 ? 0 : limited;
    }
    set_light_color(pass.light_parameters, DIFFUSE_LIGHT_PARAMETER, linear ? linear_diffuse : diffuse);
    set_light_color(pass.light_parameters, SPECULAR_LIGHT_PARAMETER, linear ? linear_specular : specular_color);
    if (exponent == 0) {
        exponent = 1;
    }
    pass.light_parameters[SHININESS_LIGHT_PARAMETER] = unit_clamped(static_cast<float>(exponent) / 127.5f);
}

void RenderPassBuilder::add_shadow_defines() {
    if (!tex_coord_modifier_parameters.empty()) {
        vertex_defines.define_with_value("TCMOD_PARAMS", tex_coord_modifier_parameters);
    }
    auto const spot_shadow_pass = setup.spot_shadow_light_pass;
    auto const spot_cookie_pass = setup.spot_cookie_light_pass;
    auto const point_spot_pass = setup.point_spot_light_pass;
    auto const shadow_cookie_pass = setup.spot_shadow_cookie_light_pass;
    RenderTargetAttachmentBit shadow_state{};
    if ((shadow & 7) == REALTIME_SHADOWS) {
        ASSERT(!setup.add_light_pass);
        vertex_defines.define("REALTIME_SHADOWS");
        fragment_defines.define("REALTIME_SHADOWS");
        ASSERT(!spot_shadow_pass && !spot_cookie_pass && !shadow_cookie_pass);
        pass_flags |= RenderTargetAttachmentBit::sun_shadows;
        shadow_state = RenderTargetAttachmentBit::sun_shadows;
    } else {
        shadow_state = (shadow & 1) != 0 ? RenderTargetAttachmentBit::sun_shadows : RenderTargetAttachmentBit{};
        auto spot_textures = true;
        if (spot_shadow_pass) {
            ASSERT(!spot_cookie_pass && !point_spot_pass && !shadow_cookie_pass);
        } else if (spot_cookie_pass) {
            ASSERT(!point_spot_pass && !shadow_cookie_pass);
        } else if (shadow_cookie_pass) {
            ASSERT(!point_spot_pass);
        } else {
            spot_textures = false;
        }
        if (spot_textures) {
            vertex_defines.define("SPOT_TEXCOORD");
            fragment_defines.define("SPOT_TEXTURES");
        }
    }
    if (setup.depth_pass && !setup.simple_depth_fragment) {
        fragment_defines.define("DEPTH_SHADOW_PASS");
    }
    if (!setup.without_depth_texture) {
        fragment_defines.define("DEPTH_TEXTURE");
        fragment_defines.define("DEFERRED_DEPTH_TEXTURE");
    }
    if (setup.refraction_mark_pass) {
        fragment_defines.define("FP_FORWARD_REFRACTION_MARK_ALPHA_PASS");
    }
    ASSERT(pass_index <= RenderPassKind::refraction_mark);
    state_flags |= shadow_state;
}

void RenderPassBuilder::set_pass_flags() {
    auto stencil_reference = [&] {
        std::uint8_t reference = lit(program.color_source) ? 5 : 1;
        if (options.shadows) {
            reference = reference | 0x8;
        }
        if (options.fog) {
            reference = reference | 0x10;
        }
        return reference;
    };
    auto store_flags = [&](PassStoreKind store_kind) {
        pass.pass_flags = pass_flags | static_cast<RenderTargetAttachmentBit>(store_kind);
        pass.state_flags = state_flags | RenderTargetAttachmentBit::frame_buffer_usage;
    };
    switch (pass_index) {
    case RenderPassKind::depth:
        store_flags(PassStoreKind::depth);
        return;
    case RenderPassKind::shadow_map:
        store_flags(PassStoreKind::shadow_map);
        if ((program.extended_options & 0x10) != 0) {
            pass.stencil = true;
            set_stencil_operations(pass, StencilOperation::keep, StencilOperation::keep, StencilOperation::replace, CompareFunction::always);
            pass.stencil_mask = 0xff;
            pass.stencil_reference = 0x40;
        } else if ((program.extended_options & 0x20) == 0 && universal_program.sort_order == SortOrder::opaque) {
            auto reference = stencil_reference();
            if (motion_stencil || motion_stencil_fallback) {
                reference = reference | 0x20;
            }
            pass.stencil = true;
            set_stencil_operations(pass, StencilOperation::keep, StencilOperation::keep, StencilOperation::replace, CompareFunction::always);
            pass.stencil_mask = 0xff;
            pass.stencil_reference = reference;
        }
        return;
    case RenderPassKind::deferred:
        store_flags(PassStoreKind::deferred);
        if ((program.extended_options & 0x20) != 0) {
            auto const reference = stencil_reference();
            pass.stencil = true;
            set_stencil_operations(pass, StencilOperation::keep, StencilOperation::keep, StencilOperation::replace, CompareFunction::less);
            pass.stencil_reference = reference;
            pass.stencil_mask = 0x7f;
        }
        return;
    case RenderPassKind::forward:
        if (options.render_path == RenderPath::diffuse_decal) {
            store_flags(PassStoreKind::diffuse_decal);
        } else if (options.render_path == RenderPath::screen) {
            store_flags(PassStoreKind::screen);
        } else if (options.render_path == RenderPath::post_fx) {
            store_flags(PassStoreKind::post_fx);
        } else {
            store_flags(PassStoreKind::forward);
        }
        return;
    case RenderPassKind::refraction_mark:
        store_flags(PassStoreKind::refraction_mark);
        return;
    default:
        store_flags(PassStoreKind::forward);
        return;
    }
}

void RenderPassBuilder::add_final_samplers() {
    if ((shadow & 7) == REALTIME_SHADOWS) {
        format_text(text, "%d", 8);
        fragment_defines.define_with_value("TEXSAMPLER_SHADOW_DEPTH0", text);
        format_text(text, "%d", 9);
        fragment_defines.define_with_value("TEXSAMPLER_SHADOW_DEPTH1", text);
        format_text(text, "%d", 10);
        fragment_defines.define_with_value("TEXSAMPLER_SHADOW_DEPTH2", text);
    }
    if (fragment_position) {
        fragment_defines.define("FRAGMENT_POSITION");
    }
    if (screen_depth) {
        environment.fragment_window_to_screen_tex_coords.register_parameter(fragment_index, fragment_defines);
    }
    if (attenuation) {
        attenuation_sampler = used_samplers[7] == 0 ? 7 : 8;
        used_samplers[7] = used_samplers[7] != 0 ? used_samplers[7] : 1;
        format_text(text, "%d", attenuation_sampler);
        fragment_defines.define_with_value("TEXSAMPLER_ATTENUATION", text);
    }
    if (position_with_back_side) {
        if (attributes.position_encoding == PositionEncoding::none) {
            attributes.position_encoding = PositionEncoding::back_side;
        } else if (attributes.position_encoding != PositionEncoding::back_side) {
            add_job_warning_formatted(job, "%s", "Internal error in material: pos encoding not compatible");
        }
    }
    if (attributes.position_encoding == PositionEncoding::back_side) {
        vertex_defines.define("POSW_CONTAINS_DATA");
    }
}

void RenderPassBuilder::add_vertex_parameters() {
    auto& parameters = pass.vertex_environment_states;
    for (auto* parameter : {&environment.vertex_ground_fog_plane, &environment.vertex_ground_fog, &environment.vertex_time,
                            &environment.object_scale, &environment.deform_vertices_lod_scale, &environment.deform_vertices_lod_scale_instanced,
                            &environment.vertex_constant_lighting_diffuse, &environment.vertex_constant_lighting_ambient,
                            &environment.vertex_current_light_position, &environment.vertex_current_light_spot_direction,
                            &environment.vertex_entity_position, &environment.vertex_model_matrix,
                            &environment.vertex_previous_frame_view_projection_matrix, &environment.vertex_model_inverted_transpose_matrix,
                            &environment.vertex_plant, &environment.vertex_plant_instanced, &environment.vertex_plant_wave,
                            &environment.vertex_tree_it_wind, &environment.vertex_fog, &environment.color_wave, &environment.alpha_wave}) {
        parameter->push_to(parameters);
    }
    if (environment.entity_color.index != -1) {
        environment.entity_color.push_to(parameters);
    } else if (environment.entity_color_linear_rgb_to_gamma.index != -1) {
        environment.entity_color_linear_rgb_to_gamma.push_to(parameters);
    } else {
        environment.linear_entity_color.push_to(parameters);
    }
    environment.shadow_safe_view_position.push_to(parameters);
    auto const& bones = environment.bone_matrices;
    if (bones.index != -1) {
        pass.vertex_queue_parameters.push_back(
            {.environment_index = static_cast<std::uint32_t>(bones.index), .parameter_index = 0, .count = bones.register_count});
    }
    auto const stage_count = environment.deform_vertices_stage_count;
    if (stage_count != 0) {
        auto const& first = environment.deform_vertices[0];
        first.rotate.push_to(parameters);
        first.move.push_to(parameters);
        first.autosprite.push_to(parameters);
        for (std::uint32_t stage = 1; stage < stage_count; ++stage) {
            auto const& later = environment.deform_vertices[stage];
            later.rotate.push_to(parameters);
            later.move.push_to(parameters);
            ASSERT(later.autosprite.index == -1);
        }
    }
    for (auto const& unit_modifiers : environment.tex_coord_modifiers) {
        for (auto const& modifiers : unit_modifiers) {
            if (modifiers.rotate.index != -1) {
                modifiers.rotate.push_to(parameters);
            } else if (modifiers.stretch.index != -1) {
                modifiers.stretch.push_to(parameters);
            } else if (modifiers.dynamic_scroll.index != -1) {
                modifiers.dynamic_scroll.push_to(parameters);
            }
        }
    }
}

void RenderPassBuilder::add_fragment_parameters() {
    auto& parameters = pass.fragment_environment_states;
    for (auto* parameter :
         {&environment.fragment_window_to_screen_tex_coords, &environment.fragment_fog, &environment.fragment_ground_fog_plane,
          &environment.fragment_ground_fog, &environment.eye_z_to_normalized, &environment.depth_buffer_to_eye_z,
          &environment.fragment_constant_lighting_diffuse, &environment.fragment_constant_lighting_ambient,
          &environment.fragment_current_light_position, &environment.fragment_current_light_spot_direction,
          &environment.fragment_current_light_diffuse, &environment.fragment_current_light_special_attenuation,
          &environment.fragment_first_extra_light_position, &environment.fragment_first_extra_light_spot_direction,
          &environment.fragment_first_extra_light_diffuse, &environment.fragment_first_extra_light_special_attenuation,
          &environment.fragment_second_extra_light_position, &environment.fragment_second_extra_light_spot_direction,
          &environment.fragment_second_extra_light_diffuse, &environment.fragment_second_extra_light_special_attenuation,
          &environment.world_to_eye_matrix, &environment.fragment_sprite_lod}) {
        parameter->push_to(parameters);
    }
    for (std::size_t color = 0; color < environment.entity_colors.size(); ++color) {
        if (environment.entity_colors[color].index != -1) {
            environment.entity_colors[color].push_to(parameters);
        } else if (environment.entity_colors_linear_rgb_to_gamma[color].index != -1) {
            environment.entity_colors_linear_rgb_to_gamma[color].push_to(parameters);
        } else {
            environment.linear_entity_colors[color].push_to(parameters);
        }
    }
}

void RenderPassBuilder::set_shader_stages() {
    auto const instanced = pass.instance_rendering;
    if (setup.simple_depth_vertex) {
        pass.vertex_path = engine::FilePath("base:data/shaders/nl3d/hardware_depthsimple.nlvp");
        pass.vertex_defines = simple_vertex_defines;
        if (instanced) {
            pass.vertex_defines.define("DEFORMVERTICES_INSTANCED_RENDERING");
        }
    } else if (setup.simple_shadow_vertex) {
        pass.vertex_path = engine::FilePath("base:data/shaders/nl3d/hardware_depthtexsimple.nlvp");
        pass.vertex_defines = simple_vertex_defines;
        if (instanced) {
            pass.vertex_defines.define("DEFORMVERTICES_INSTANCED_RENDERING");
        }
        if (!no_pixel_clip) {
            pass.vertex_defines.define("PIXELCLIP");
        }
    } else {
        pass.vertex_path = engine::FilePath("base:data/shaders/nl3d/hardware.nlvp");
        pass.vertex_defines = vertex_defines;
        add_vertex_parameters();
    }
    std::string name = "EnumPass";
    name.append(std::to_string(static_cast<std::int32_t>(pass_index)));
    if (setup.simple_depth_fragment) {
        pass.fragment_path = engine::FilePath("base:data/shaders/nl3d/hardware_depthsimple.nlfp");
        pass.fragment_text.assign(name.c_str());
        return;
    }
    if (setup.simple_shadow_fragment) {
        pass.fragment_path = engine::FilePath("base:data/shaders/nl3d/hardware_depthtexsimple.nlfp");
        pass.fragment_defines.values.clear();
        pass.fragment_defines.define("DEFERRED_DEPTH_TEXTURE");
        if (!no_pixel_clip) {
            pass.fragment_defines.define("PIXELCLIP");
        }
        pass.fragment_text.assign(name.c_str());
        return;
    }
    if (RendererStaticFlags::instance().core_profile_context) {
        fragment_defines.define("RENDERER_NEW_TEX_FORMATS");
    }
    if (RenderOptions::instance().separate_emission) {
        fragment_defines.define("SEPARATE_EMISSION");
    }
    fragment_defines.define("DEFERRED_COMPRESSED_NORMALS");
    if (physically_based) {
        fragment_defines.define("PP_NL3D_PBR_LIGHTING");
    }
    pass.fragment_path = engine::FilePath("base:data/shaders/nl3d/hardware.nlfp");
    pass.fragment_defines = fragment_defines;
    pass.fragment_text.assign(name.c_str());
    add_fragment_parameters();
}

void RenderPassBuilder::add_textures() {
    if ((shadow & 7) == REALTIME_SHADOWS) {
        ASSERT(!setup.add_light_pass);
        pass.add_texture(8).set_engine_texture(3);
        pass.add_texture(9).set_engine_texture(4);
        pass.add_texture(10).set_engine_texture(5);
    }
    if (attenuation_sampler != NO_SAMPLER) {
        pass.add_texture(attenuation_sampler).set_engine_texture(9);
    }
    if (spot_cookie_sampler != NO_SAMPLER) {
        pass.add_texture(spot_cookie_sampler).set_engine_texture(0xe);
    }
    if (spot_shadow_sampler != NO_SAMPLER) {
        pass.add_texture(spot_shadow_sampler).set_engine_texture(0xd);
    }
    if (setup.simple_depth_fragment || setup.simple_shadow_fragment || unit_count < 1) {
        return;
    }
    for (std::int32_t unit_index = 0; unit_index < unit_count; ++unit_index) {
        bind_tex_unit(*units[static_cast<std::size_t>(unit_index)], unit_index);
    }
}

void RenderPassBuilder::bind_tex_unit(TexUnit const& unit, std::int32_t unit_index) {
    auto const source = unit.source;
    if (source == TexUnitSource::none || source > TexUnitSource::screen_depth) {
        return;
    }
    auto const sampler = primary_samplers[static_cast<std::size_t>(unit_index)];
    switch (source) {
    case TexUnitSource::color_map: {
        ASSERT(sampler != NO_SAMPLER);

        auto& texture = pass.add_texture(sampler);
        texture.type = TextureBindingType::texture;
        assign_texture(texture, create_constant_color_texture(static_cast<std::uint32_t>(unit.source_value), linear));
        return;
    }
    case TexUnitSource::forward_tex_coord:
        return;
    case TexUnitSource::cube_map:
        ASSERT(sampler != NO_SAMPLER);

        bind_cube_map(unit, sampler);
        return;
    case TexUnitSource::water_normal_map: {
        ASSERT(sampler != NO_SAMPLER);

        auto& texture = pass.add_texture(sampler);
        texture.type = TextureBindingType::texture;
        ASSERT(water_bump_helper);
        texture.texture = water_bump_helper.get()->bump_texture();
        if (!texture.texture) {
            assign_texture(texture, white_texture());
            return;
        }
        texture.secondary_texture = water_bump_helper;
        return;
    }
    case TexUnitSource::entity_video: {
        ASSERT(sampler != NO_SAMPLER);

        auto const secondary = secondary_samplers[static_cast<std::size_t>(unit_index)];
        ASSERT(secondary != NO_SAMPLER);
        ASSERT(secondary == sampler + 1);
        auto& texture = pass.add_texture(sampler);
        texture.type = TextureBindingType::queued_texture;
        texture.value = static_cast<std::uint32_t>(unit_index);
        return;
    }
    case TexUnitSource::texture_handle:
        ASSERT(sampler != NO_SAMPLER);

        pass.add_texture(sampler).set_extra_texture(unit.source_value, material);
        return;
    case TexUnitSource::entity:
        ASSERT(sampler != NO_SAMPLER);

        bind_entity(unit, sampler);
        return;
    case TexUnitSource::engine_texture:
    case TexUnitSource::engine_texture_with_files: {
        ASSERT(sampler != NO_SAMPLER);

        auto& texture = pass.add_texture(sampler);
        texture.type = TextureBindingType::texture_slot;
        texture.value = static_cast<std::uint32_t>(unit.source_value);
        return;
    }
    case TexUnitSource::radial_falloff: {
        ASSERT(sampler != NO_SAMPLER);

        auto& texture = pass.add_texture(sampler);
        texture.type = TextureBindingType::texture;
        assign_texture(texture, radial_falloff_texture());
        return;
    }
    case TexUnitSource::object_texture: {
        ASSERT(sampler != NO_SAMPLER);

        auto& texture = pass.add_texture(sampler);
        texture.type = TextureBindingType::queued_unit;
        return;
    }
    case TexUnitSource::screen_depth:
        ASSERT(sampler == screen_depth_sampler);
        ASSERT(screen_depth_sampler != NO_SAMPLER);
        return;
    default:
        ASSERT(sampler != NO_SAMPLER);

        bind_generic_texture(unit, sampler);
        return;
    }
}

void RenderPassBuilder::bind_generic_texture(TexUnit const& unit, std::int32_t sampler) {
    auto& texture = pass.add_texture(sampler);
    auto const texture_flags = static_cast<std::uint32_t>(unit.texture_flags);
    TextureFlag flags = {};
    flags = with_flag(flags, TextureFlag::no_resize, (texture_flags & 1) != 0);
    flags = with_flag(flags, TextureFlag::mipmaps, (texture_flags & 2) == 0);
    flags = with_flag(flags, TextureFlag::no_compress, (texture_flags & 4) != 0);
    flags = with_flag(flags, TextureFlag::resize_cube_faces, (texture_flags & 0x40) != 0);
    flags = with_flag(flags, TextureFlag::point_filter, (texture_flags & 8) != 0);
    flags = with_flag(flags, TextureFlag::fix_zero_alpha, (texture_flags & 0x10) != 0);
    flags = with_flag(flags, TextureFlag::alpha_coverage, (texture_flags & 0x20) != 0);
    if (unit.internal_format == TextureColorSpace::srgb) {
        flags = flags | TextureFlag::srgb;
    }
    if (unit.wrap_mode == WrapMode::clamp) {
        flags = flags | clamped_texture_flags;
    }
    auto const bump_mode = unit.bump_mode;
    auto pixel_format = PixelFormat::none;
    if (bump_mode != BumpMode::none) {
        flags = (flags & ~TextureFlag::srgb) | TextureFlag::no_compress;
        pixel_format = PixelFormat::rgba8;
    } else if (unit.internal_format == TextureColorSpace::linear_rgb) {
        flags = flags & ~(TextureFlag::srgb | TextureFlag::srgb_scaling);
        pixel_format = alpha_textures ? PixelFormat::rgba8 : PixelFormat::rgbx8;
    } else if (unit.internal_format == TextureColorSpace::linear_gray) {
        flags = (flags & ~(TextureFlag::srgb | TextureFlag::srgb_scaling)) | TextureFlag::single_channel;
        pixel_format = RendererStaticFlags::instance().core_profile_context ? PixelFormat::r8 : PixelFormat::luminance8;
    } else {
        if (linear) {
            flags = flags | TextureFlag::srgb;
        }
        pixel_format = alpha_textures ? PixelFormat::rgba8 : PixelFormat::rgbx8;
    }
    auto scaled = false;
    auto parallax = false;
    auto scale = 0.0f;
    if (bump_mode == BumpMode::height_gloss) {
        scale = unit.height_scale;
        scaled = true;
    } else if (bump_mode == BumpMode::height_with_parallax) {
        scale = unit.height_scale;
        scaled = true;
        parallax = true;
    }
    if (unit.source == TexUnitSource::material_texture) {
        if (material->texture.text.empty()) {
            texture.type = TextureBindingType::texture;
            assign_texture(texture, create_constant_color_texture(0xffffffff, false));
        } else {
            std::vector<FilePath> paths(1);
            directory.resolve_relative(material->texture, paths[0]);
            texture.load(job, false, paths, &flags, pixel_format, scaled, parallax, scale);
        }
    } else if (unit.source == TexUnitSource::animated_map) {
        texture.load_animated(job, unit.files, &flags, pixel_format, scaled, parallax, unit.animation_frequency, scale);
    } else {
        std::vector<FilePath> paths(1);
        if (!unit.files.empty()) {
            if (unit.files[0].text.empty()) {
                Tools::intern_error("Empty path");
            }
            paths[0] = unit.files[0];
        }
        texture.load(job, false, paths, &flags, pixel_format, scaled, parallax, scale);
    }
    texture.flags = flags;
}

void RenderPassBuilder::bind_cube_map(TexUnit const& unit, std::int32_t sampler) {
    auto& texture = pass.add_texture(sampler);
    auto const texture_flags = static_cast<std::uint32_t>(unit.texture_flags);
    auto flags = unit.wrap_mode == WrapMode::repeat ? TextureFlag{} : clamped_texture_flags;
    flags = with_flag(flags, TextureFlag::resize_cube_faces, (texture_flags & 0x40) != 0);
    auto const color_space = unit.internal_format;
    auto const with_linear = linear ? flags | TextureFlag::srgb : flags;
    if (color_space != TextureColorSpace::linear_rgb && color_space != TextureColorSpace::linear_gray) {
        flags = with_linear;
    }
    auto const bump_mode = unit.bump_mode;
    if (bump_mode != BumpMode::none) {
        flags = (flags & ~(TextureFlag::srgb | TextureFlag::srgb_scaling | TextureFlag::fix_zero_alpha | TextureFlag::multisample |
                           TextureFlag::alpha_coverage | TextureFlag::coordinate_bounds | TextureFlag::single_channel)) |
                TextureFlag::no_compress;
    }
    if ((texture_flags & 4) != 0) {
        flags |= TextureFlag::no_compress;
    }
    if ((texture_flags & 1) != 0) {
        flags |= TextureFlag::no_resize;
    }
    if ((texture_flags & 0x10) != 0) {
        flags |= TextureFlag::fix_zero_alpha;
    }
    if ((texture_flags & 0x20) != 0) {
        flags |= TextureFlag::alpha_coverage;
    }
    if (color_space == TextureColorSpace::srgb) {
        flags = flags | TextureFlag::srgb;
    }
    auto const pixel_format = alpha_textures || bump_mode != BumpMode::none ? PixelFormat::rgba8 : PixelFormat::rgbx8;
    auto scaled = false;
    auto parallax = false;
    auto scale = 0.0f;
    if (bump_mode == BumpMode::height_gloss) {
        scale = unit.height_scale;
        scaled = true;
    } else if (bump_mode == BumpMode::height_with_parallax) {
        scale = unit.height_scale;
        scaled = true;
        parallax = true;
    }
    texture.load(job, true, unit.files, &flags, pixel_format, scaled, parallax, scale);
}

void RenderPassBuilder::bind_entity(TexUnit const& unit, std::int32_t sampler) {
    auto& texture = pass.add_texture(sampler);
    texture.type = TextureBindingType::queued_pair;
    texture.value = static_cast<std::uint32_t>(unit.source_value);
    texture.flags = {};
    auto const color_space = unit.internal_format;
    TextureFlag flags = {};
    if (color_space != TextureColorSpace::linear_rgb && color_space != TextureColorSpace::linear_gray &&
        (color_space == TextureColorSpace::srgb || linear)) {
        flags = TextureFlag::srgb;
        texture.flags = flags;
    }
    if (unit.wrap_mode != WrapMode::repeat) {
        flags = flags | clamped_texture_flags;
        texture.flags = flags;
    }
    auto const texture_flags = static_cast<std::uint32_t>(unit.texture_flags);
    if ((texture_flags & 0x37) == 2 && color_space != TextureColorSpace::linear_gray) {
        return;
    }
    flags = with_flag(flags, TextureFlag::no_resize, (texture_flags & 1) != 0);
    flags = with_flag(flags, TextureFlag::no_compress, (texture_flags & 4) != 0);
    flags = with_flag(flags, TextureFlag::fix_zero_alpha, (texture_flags & 0x10) != 0);
    flags = with_flag(flags, TextureFlag::alpha_coverage, (texture_flags & 0x20) != 0);
    flags = with_flag(flags, TextureFlag::mipmaps, (texture_flags & 2) == 0);
    texture.flags = color_space == TextureColorSpace::linear_gray ? (flags & ~(TextureFlag::srgb | TextureFlag::srgb_scaling)) | TextureFlag::single_channel
                                                                  : flags;
}
}

void set_move_deform_parameters(EnvParam& parameter, DeformVerticesStage const& stage) {
    parameter.values = MoveParameters{
        .wave =
            {
                .function = stage.wave_function,
                .base = stage.parameters[3],
                .amplitude = stage.parameters[6],
                .phase = stage.parameters[4],
                .frequency = stage.parameters[5],
            },
        .direction = {.x = stage.parameters[0], .y = stage.parameters[1], .z = stage.parameters[2]},
    };
}

void set_tree_it_wind_parameters(EnvParam& parameter, DeformVerticesStage const& stage) {
    auto const swing = stage.parameters[1];
    auto const strength = stage.parameters[0] * stage.parameters[0];
    auto squared = strength * strength;
    if (squared <= 0.01f) {
        squared = 0.01f;
    }
    parameter.values = TreeWindParameters{.distance_falloff = 1.0f / squared, .swing = swing};
}

void RenderProgramEnvParams::generate_bump_map_code(std::int32_t& fragment_index, ShaderDefines& vertex_defines, ShaderDefines& fragment_defines,
                                                    bool& needs_normal, bool& needs_tangent, bool& needs_bitangent, TexUnit const& unit,
                                                    std::int32_t unit_index, bool first_bump_unit, bool last_bump_unit, bool parallax,
                                                    bool& parallax_active, std::shared_ptr<FrameRenderHelper>& water_bump_helper, std::string& code,
                                                    float parallax_scale) {
    ASSERT(unit_index != -1);
    std::string texture;
    std::string transform;
    format_text(texture, "tTex%d", unit_index);
    if (first_bump_unit) {
        fragment_defines.define_with_value("BUMP_TEXTEMP", texture);
    }
    auto channels = NormalMapChannels::rgb;
    auto flips_y = false;
    if (unit.source == TexUnitSource::water_normal_map) {
        if (!water_bump_helper) {
            water_bump_helper = shared_frame_render_helper();
        }
        channels = water_bump_helper.get()->normal_map_channels();
    } else {
        channels = unit.normal_map_channels;
        if (unit.bump_mode == BumpMode::normal_gloss || unit.bump_mode == BumpMode::normal_with_parallax) {
            flips_y = ((unit.texture_flags >> 7) & 1) != 0;
        }
    }
    auto world_coordinates = false;
    auto append_texture = [&](char const* suffix) {
        code.append(texture);
        code.append(suffix);
    };
    auto append_unpacked = [&](char const* swizzle, char const* fill, char const* length_swizzle, char const* minimum, char const* square_root,
                               char const* result) {
        append_texture(" = ");
        append_texture(swizzle);
        append_texture(fill);
        code.append("t0.x = dp3(");
        append_texture(".xyzw, -");
        append_texture(length_swizzle);
        code.append(minimum);
        code.append(square_root);
        append_texture(result);
    };
    switch (channels) {
    case NormalMapChannels::red_green:
        append_unpacked(".xyyy * cUncompressNormalConstants.x + cUncompressNormalConstants.y; ", ".zw = cUncompressNormalConstants.zzzw; ",
                        ".xyww); ", "t0.x = max(t0.x, cUncompressNormalMinZ.x); ", "t0.y = rsq(t0.x); ", ".z = t0.x * t0.y; ");
        append_texture(".w = cUncompressNormalConstants.z; ");
        break;
    case NormalMapChannels::red_alpha:
        append_unpacked(".xwww * cUncompressNormalConstants.x + cUncompressNormalConstants.y; ", ".zw = cUncompressNormalConstants.zzzw; ",
                        ".xyww); ", "t0.x = max(t0.x, cUncompressNormalMinZ.x);  ", "t0.y = rsq(t0.x);  ", ".z = t0.x * t0.y;  ");
        append_texture(".w = cUncompressNormalConstants.z; ");
        break;
    case NormalMapChannels::alpha_red:
        append_unpacked(".wxxx * cUncompressNormalConstants.x + cUncompressNormalConstants.y; ", ".zw = cUncompressNormalConstants.zzzw; ",
                        ".xyww); ", "t0.x = max(t0.x, cUncompressNormalMinZ.x); ", "t0.y = rsq(t0.x); ", ".z = t0.x * t0.y; ");
        append_texture(".w = cUncompressNormalConstants.z; ");
        break;
    case NormalMapChannels::world_rgb:
        append_texture(".xyz = ");
        append_texture(" * cUncompressNormalConstants.x + cUncompressNormalConstants.y; ");
        world_coordinates = true;
        break;
    case NormalMapChannels::world_red_green:
        append_unpacked(".xyyy * cUncompressNormalConstants.x + cUncompressNormalConstants.y; ", ".yw = cUncompressNormalConstants.zzzw; ",
                        ".xwzw); ", "t0.x = max(t0.x, cUncompressNormalMinZ.x); ", "t0.y = rsq(t0.x); ", ".y = t0.x * t0.y; ");
        append_texture(".w = cUncompressNormalConstants.z; ");
        world_coordinates = true;
        break;
    case NormalMapChannels::world_red_alpha:
        append_unpacked(".xwww * cUncompressNormalConstants.x + cUncompressNormalConstants.y; ", ".yw = cUncompressNormalConstants.zzzw; ",
                        ".xwzw); ", "t0.x = max(t0.x, cUncompressNormalMinZ.x); ", "t0.y = rsq(t0.x); ", ".y = t0.x * t0.y; ");
        append_texture(".w = cUncompressNormalConstants.z; ");
        world_coordinates = true;
        break;
    default:
        append_texture(".xyz = ");
        append_texture(" * cUncompressNormalConstants.x + cUncompressNormalConstants.y; ");
        break;
    }
    if (flips_y) {
        append_texture(".y = -");
        append_texture(".y; ");
    }
    if (!first_bump_unit) {
        code.append("BUMP_TEXTEMP.xyz = BUMP_TEXTEMP + ");
        append_texture("; ");
    }
    if (!last_bump_unit) {
        return;
    }
    fragment_defines.define_with_value("UNCOMPRESS_BUMP_TEXTEMP", code);
    if (world_coordinates) {
        vertex_defines.define("RGBGEN_BUMPLIGHTING_WORLDCOORDS");
        fragment_defines.define("RGBGEN_BUMPLIGHTING_WORLDCOORDS");
        needs_normal = true;
        world_to_eye_matrix.register_parameter(fragment_index, fragment_defines);
    } else {
        needs_normal = true;
        needs_tangent = true;
        needs_bitangent = true;
        if (unit.tc_gen == TcGen::world_position) {
            Vector3<float> s;
            Vector3<float> t;
            unit.get_tc_gen_s(s);
            unit.get_tc_gen_t(t);
            auto const absolute_s_x = std::fabs(s.x);
            auto const absolute_s_y = std::fabs(s.y);
            auto const largest_s = absolute_s_y > absolute_s_x ? absolute_s_y : absolute_s_x;
            auto const absolute_t_x = std::fabs(t.x);
            auto const absolute_t_y = std::fabs(t.y);
            auto const largest_t = absolute_t_y > absolute_t_x ? absolute_t_y : absolute_t_x;
            auto const absolute_s_z = std::fabs(s.z);
            auto const absolute_t_z = std::fabs(t.z);
            transform.clear();
            auto first_s = 0.0f;
            auto first_t = 0.0f;
            auto second_s = 0.0;
            auto second_t = 0.0;
            if (!(absolute_s_y > absolute_s_x) && !(absolute_s_z > largest_s) && absolute_t_z > largest_t) {
                if (s.x > 0.0f) {
                    first_s = 1.0f;
                    transform.append("t1.x = t0.x; ");
                } else {
                    first_s = -1.0f;
                    transform.append("t1.x = -t0.x; ");
                }
                transform.append("t1.y = t0.z; ");
                if (t.z > 0.0f) {
                    transform.append("t1.z = t0.y; ");
                    second_t = 1.0;
                } else {
                    transform.append("t1.z = -t0.y; ");
                    second_t = -1.0;
                }
            } else if (absolute_s_z > largest_s && !(absolute_t_y > absolute_t_x) && !(absolute_t_z > largest_t)) {
                if (t.x > 0.0f) {
                    first_t = 1.0f;
                    transform.append("t1.x = t0.y; ");
                } else {
                    first_t = -1.0f;
                    transform.append("t1.x = -t0.y; ");
                }
                transform.append("t1.y = t0.z; ");
                if (s.z > 0.0f) {
                    second_s = 1.0;
                    transform.append("t1.z = t0.x; ");
                } else {
                    second_s = -1.0;
                    transform.append("t1.z = -t0.x; ");
                }
            }
            if (!transform.empty()) {
                fragment_defines.define_with_value("BITANGENT_TANGENT_WORKAROUND_TRANSFORM_NORMAL_FOR_TCGEN", transform);
                world_to_eye_matrix.register_parameter(fragment_index, fragment_defines);
                format_text(transform, "t3 = {%g, %g, %g, 0}; t4 = {%g, %g, %g, 0}; ", to_double(first_s), 0.0, to_double(first_t), second_s, 0.0,
                            second_t);
                fragment_defines.define_with_value("BITANGENT_TANGENT_WORKAROUND_SET_MATRIX_FOR_TCGEN", transform);
            }
        }
    }
    if (!parallax) {
        return;
    }
    parallax_active = true;
    fragment_defines.define("PARALLAX_MAPPING");
    ASSERT(static_cast<std::uint32_t>(unit_index) < 4);
    std::array<char, 100> sampler{};
    std::snprintf(sampler.data(), sampler.size(), "tex%d_primarySampler", unit_index);
    fragment_defines.define_with_text("PARALLAX_MAPPING_SAMPLER", sampler.data());
    std::array<char, 0x32> coordinate{};
    std::snprintf(coordinate.data(), coordinate.size(), "iTex%d", unit_index);
    fragment_defines.define_with_text("PARALLAX_MAPPING_TEXCOORD", coordinate.data());
    format_text(transform, "%g", to_double(parallax_scale));
    fragment_defines.define_with_value("PARALLAX_MAPPING_SCALE", transform);
}

std::unique_ptr<RenderPass> Renderer::create_render_pass(JobState& job, ShaderProgram* program, ShaderCore const* core, Material* material,
                                                         FilePath const& directory, RenderPassKind kind, std::uint32_t shadow, FogOption fog,
                                                         LightOption light, UniversalRenderProgram& universal_program, RenderPassOptions const& options,
                                                         VertexAttributeArrays& attributes) {
    auto const instanced = instance_rendering(*program, universal_program, attributes.flags);
    auto const acceptance = accept_pass(*program, options, kind, shadow, fog, light);
    if (!acceptance.accepted) {
        return nullptr;
    }
    auto result = std::make_unique<RenderPass>();
    result->instance_rendering = instanced;
    PassSetup setup = {
        .blended = acceptance.blended,
        .depth_only = acceptance.depth_only,
        .additive_light = acceptance.additive_light,
        .source_factor = acceptance.source_factor,
        .destination_factor = acceptance.destination_factor,
    };
    setup.classify_pass(*program, options, kind, shadow);
    setup.classify_variants(shadow, fog, light);
    setup.lighting_mode = lighting_mode(program->color_source, kind, shadow);
    setup.classify_reflection(*program, kind);
    setup.classify_alpha_test(*program, options);
    ASSERT(static_cast<std::uint32_t>(universal_program.max_bone_count) <= MAXIMUM_BONES_PER_RENDER_LIST);
    RenderPassBuilder builder(job, *program, core, material, directory, kind, shadow, universal_program, options, attributes, *result, setup);
    builder.build();
    return result;
}

std::weak_ptr<FrameRenderHelper>& frame_render_helper() {
    static std::weak_ptr<FrameRenderHelper> helper;
    return helper;
}

std::shared_ptr<FrameRenderHelper> shared_frame_render_helper() {
    auto& instance = frame_render_helper();
    auto helper = instance.lock();
    if (helper != nullptr) {
        return helper;
    }
    helper = std::make_shared<FrameRenderHelper>();
    instance = helper;
    return helper;
}
}
