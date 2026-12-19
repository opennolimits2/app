#include "nolimits/renderer_objects.hpp"

#include "engine/engine_option.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/job_state.hpp"
#include "engine/light_attenuation_texture.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/program_environment.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/shader_defines.hpp"
#include "engine/shader_program.hpp"
#include "engine/shader_source.hpp"
#include "engine/shadow_reset.hpp"
#include "engine/texture_creation.hpp"
#include "engine/texture_load_options.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_intern.hpp"
#include "nolimits/occlusion_query_pool.hpp"
#include "nolimits/settings.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <utility>

namespace nolimits {
namespace {
constexpr auto default_shader_flags = engine::ShaderFlag::screen_space;
constexpr auto light_halo_shader_flags = engine::ShaderFlag::screen_space | engine::ShaderFlag::float_color;
constexpr engine::ShaderFlag point_light_shader_flags{};
constexpr engine::TextureFlag halo_texture_flags =
    engine::TextureFlag::srgb | engine::TextureFlag::srgb_scaling | engine::clamped_texture_flags | engine::TextureFlag::mipmaps;
constexpr std::int32_t HALO_ENGINE_TEXTURE = 0x2f;
constexpr auto vr_dot_program_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                                        engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                        engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::no_depth_write |
                                        engine::ShaderProgramOption::linear_shading;
constexpr auto light_halo_program_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                                            engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                            engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::no_depth_write |
                                            engine::ShaderProgramOption::linear_shading | engine::ShaderProgramOption::linear_rgb_to_gamma;
constexpr auto bounding_box_program_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                                              engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                              engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::linear_shading;
constexpr auto bounding_box_on_top_program_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                                                     engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                                     engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::no_depth_write |
                                                     engine::ShaderProgramOption::linear_shading;
constexpr auto test_texture_program_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                                              engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                              engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::no_depth_write |
                                              engine::ShaderProgramOption::linear_shading;
constexpr std::uint16_t vr_dot_texture_flags = 5;
constexpr std::int32_t ROTATION_DISC_SIZE = 32;
constexpr std::int32_t TONE_MAPPING_MODE_COUNT = 5;
constexpr std::int32_t SAMPLE_COUNT_MODE_COUNT = 3;

constexpr std::array<char const*, 3> RESOLVE_DEPTH_MESSAGES = {
    "Deferred resolve depth MSAA 2X...\n",
    "Deferred resolve depth MSAA 4X...\n",
    "Deferred resolve depth MSAA 8X...\n",
};

constexpr std::array<char const*, 3> MSAA_EDGE_DETECTION_MESSAGES = {
    "Deferred msaa edge detection MSAA 2X...\n",
    "Deferred msaa edge detection MSAA 4X...\n",
    "Deferred msaa edge detection MSAA 8X...\n",
};

struct LightShaderGroup {
    std::array<std::shared_ptr<engine::Shader>, 3> RendererObjects::* shaders = nullptr;
    std::array<PointLightVolume, 3> MainContext::* volumes = nullptr;
    char const* message;
    char const* shader_path;
    engine::ShaderFlag flags;
    bool high_quality_shadows;
    bool inside = false;
};

constexpr std::array LIGHT_SHADER_GROUPS = {
    LightShaderGroup{.shaders = &RendererObjects::point_light_inside_shaders,
                     .message = "Deferred point light inside...\n",
                     .shader_path = "base:data/shaders/deferred/pointlightinside.nlrp",
                     .flags = point_light_shader_flags,
                     .high_quality_shadows = false},
    LightShaderGroup{.shaders = &RendererObjects::point_light_outside_shaders,
                     .message = "Deferred point light outside...\n",
                     .shader_path = "base:data/shaders/deferred/pointlightoutside.nlrp",
                     .flags = point_light_shader_flags,
                     .high_quality_shadows = false},
    LightShaderGroup{.volumes = &MainContext::spot_light_outside_volumes,
                     .message = "Deferred spot light outside...\n",
                     .shader_path = "base:data/shaders/deferred/spotlightoutside.nlrp",
                     .flags = point_light_shader_flags,
                     .high_quality_shadows = false,
                     .inside = false},
    LightShaderGroup{.volumes = &MainContext::spot_light_inside_volumes,
                     .message = "Deferred spot light inside...\n",
                     .shader_path = "base:data/shaders/deferred/spotlightinside.nlrp",
                     .flags = point_light_shader_flags,
                     .high_quality_shadows = false,
                     .inside = true},
    LightShaderGroup{.volumes = &MainContext::spot_light_cookie_outside_volumes,
                     .message = "Deferred spot light cookie outside...\n",
                     .shader_path = "base:data/shaders/deferred/spotlightcookieoutside.nlrp",
                     .flags = point_light_shader_flags,
                     .high_quality_shadows = false,
                     .inside = false},
    LightShaderGroup{.volumes = &MainContext::spot_light_cookie_inside_volumes,
                     .message = "Deferred spot light cookie inside...\n",
                     .shader_path = "base:data/shaders/deferred/spotlightcookieinside.nlrp",
                     .flags = point_light_shader_flags,
                     .high_quality_shadows = false,
                     .inside = true},
    LightShaderGroup{.volumes = &MainContext::spot_light_shadow_outside_volumes,
                     .message = "Deferred spot light shadow outside...\n",
                     .shader_path = "base:data/shaders/deferred/spotlightshadowoutside.nlrp",
                     .flags = point_light_shader_flags,
                     .high_quality_shadows = true,
                     .inside = false},
    LightShaderGroup{.volumes = &MainContext::spot_light_shadow_inside_volumes,
                     .message = "Deferred spot light shadow inside...\n",
                     .shader_path = "base:data/shaders/deferred/spotlightshadowinside.nlrp",
                     .flags = point_light_shader_flags,
                     .high_quality_shadows = true,
                     .inside = true},
    LightShaderGroup{.volumes = &MainContext::spot_light_shadow_cookie_outside_volumes,
                     .message = "Deferred spot light shadow cookie outside...\n",
                     .shader_path = "base:data/shaders/deferred/spotlightshadowcookieoutside.nlrp",
                     .flags = point_light_shader_flags,
                     .high_quality_shadows = true,
                     .inside = false},
    LightShaderGroup{.volumes = &MainContext::spot_light_shadow_cookie_inside_volumes,
                     .message = "Deferred spot light shadow cookie inside...\n",
                     .shader_path = "base:data/shaders/deferred/spotlightshadowcookieinside.nlrp",
                     .flags = point_light_shader_flags,
                     .high_quality_shadows = true,
                     .inside = true},
};

}

struct ToneMappingVariant {
    char const* define;
    char const* message;
};

namespace {
engine::FilePath halo_texture_path() {
    engine::FilePath path("base:data/textures/halo/halo.png");
    path.normalize();
    return path;
}

void log_creation(char const* message) {
    engine::leveled_log()(engine::LogLevel::detail, "%s", message);
}

void log_creation_if_missing(std::shared_ptr<engine::Shader> const& shader, char const* message) {
    if (shader != nullptr) {
        return;
    }
    log_creation(message);
}

}

namespace {

void assign_required_shader(std::shared_ptr<engine::Shader>& target, engine::JobState& job, engine::Material* material,
                            engine::ShaderDefineSet const* defines, engine::ShaderFlag flags) {
    engine::FilePath const path{};
    auto const shader = engine::create_material_shader(job, material, path, defines, &flags, 0);
    target = *require_shader(&shader);
}

std::shared_ptr<engine::ShaderProgram> make_fixed_function_program(engine::ShaderProgramOption options) {
    auto program = engine::make_shader_program();
    program->render_path = engine::RenderPath::forward;
    program->options |= options;
    return program;
}

void load_material_shader_source(engine::Material* material, engine::JobState& job, char const* shader_path,
                                 engine::ShaderDefineSet const* defines) {
    auto const path = engine::FilePath(shader_path);
    auto source = engine::load_shader_source(job, path, defines);
    material->set_shader_source_moved(source);
}

void create_loaded_shader(std::shared_ptr<engine::Shader>& target, engine::JobState& job, char const* shader_path,
                          engine::ShaderDefineSet const* source_defines, engine::ShaderDefineSet const* shader_defines) {
    target.reset();
    auto const material = engine::Material::create();
    load_material_shader_source(material.get(), job, shader_path, source_defines);
    assign_required_shader(target, job, material.get(), shader_defines, default_shader_flags);
}

}

template <typename Configure>
void Main::create_sun_shader(std::shared_ptr<engine::Shader>& target, engine::JobState& job, engine::ShaderSource const& source, Configure const& configure) {
    engine::ShaderDefineSet defines;
    target.reset();
    auto const material = engine::Material::create();
    material->set_shader_source(source);
    configure(defines);
    assign_required_shader(target, job, material.get(), &defines, default_shader_flags);
}

namespace {

template <typename Configure>
void create_source_shader(std::shared_ptr<engine::Shader>& target, engine::JobState& job, engine::ShaderSource const& source, engine::ShaderFlag flags,
                          Configure const& configure) {
    target.reset();
    auto const material = engine::Material::create();
    material->set_shader_source(source);
    engine::ShaderDefineSet defines;
    configure(defines);
    assign_required_shader(target, job, material.get(), &defines, flags);
}

engine::ShaderSource loaded_shader_source(engine::JobState& job, char const* shader_path) {
    engine::ShaderSource source;
    source.load(job, engine::FilePath(shader_path));
    return source;
}

void create_test_texture_shader(GlobalMaterialShaders& shaders, engine::JobState& job) {
    log_creation_if_missing(shaders.test_texture_shader, "Test texture...\n");
    shaders.test_texture_shader.reset();
    auto const material = engine::Material::create();
    auto const program = make_fixed_function_program(test_texture_program_options);
    program->set_depth_function_always();
    program->set_color_from_vertex();
    program->set_alpha_from_vertex();
    auto* unit = program->tex_unit(0);
    unit->set_engine_texture(HALO_ENGINE_TEXTURE);
    unit->set_tc_gen_base();
    program->shader_core = "result = mul(color, tex0);";
    material->set_shader_program(program);
    assign_required_shader(shaders.test_texture_shader, job, material.get(), nullptr, default_shader_flags);
}

void create_copy_shader(std::shared_ptr<engine::Shader>& target, engine::JobState& job, char const* shader_path) {
    log_creation_if_missing(target, "Copy depth texture...\n");
    create_loaded_shader(target, job, shader_path, nullptr, nullptr);
}

void create_vr_dot_shader(RendererObjects& objects, engine::JobState& job) {
    objects.vr_dot_shader.reset();
    auto const material = engine::Material::create();
    auto const program = make_fixed_function_program(vr_dot_program_options);
    program->set_transparency();
    program->set_depth_function_always();
    program->set_color_from_vertex();
    program->set_alpha_from_vertex();
    auto* unit = program->tex_unit(0);
    unit->set_map(engine::FilePath("base:data/cursors/vr_dot.png"));
    unit->set_tc_gen_base();
    unit->texture_flags |= vr_dot_texture_flags;
    program->shader_core = "result = mul(color, tex0);";
    material->set_shader_program(program);
    assign_required_shader(objects.vr_dot_shader, job, material.get(), nullptr, default_shader_flags);
}

void create_light_halo_shader(RendererObjects& objects, engine::JobState& job) {
    log_creation_if_missing(objects.light_halo_shader, "Light Halo...\n");
    objects.light_halo_shader.reset();
    auto const material = engine::Material::create();
    auto const program = make_fixed_function_program(light_halo_program_options);
    program->set_depth_function_always();
    program->set_color_from_vertex();
    program->set_alpha_from_vertex();
    program->set_custom_blend(engine::BlendFactor::source_alpha, engine::BlendFactor::one);
    auto* unit = program->tex_unit(0);
    unit->set_engine_texture(HALO_ENGINE_TEXTURE);
    unit->set_tc_gen_base();
    program->shader_core = "result = mul(color, tex0);";
    material->set_shader_program(program);
    assign_required_shader(objects.light_halo_shader, job, material.get(), nullptr, light_halo_shader_flags);
}

void load_halo_texture(RendererObjects& objects, engine::JobState& job) {
    auto& texture = objects.halo_texture;
    texture.reset();
    auto const path = halo_texture_path();
    auto flags = halo_texture_flags;
    texture = engine::load_texture(job, path, engine::PixelFormat::rgba8, &flags, nullptr);
}

void create_bounding_box_shader(RendererObjects& objects, engine::JobState& job) {
    log_creation_if_missing(objects.bounding_box_shader, "Bounding Boxes...\n");
    objects.bounding_box_shader.reset();
    auto const material = engine::Material::create();
    auto const program = make_fixed_function_program(bounding_box_program_options);
    program->set_color_from_vertex();
    material->set_shader_program(program);
    assign_required_shader(objects.bounding_box_shader, job, material.get(), nullptr, default_shader_flags);
}

void create_bounding_box_on_top_shader(RendererObjects& objects, engine::JobState& job) {
    objects.bounding_box_on_top_shader.reset();
    auto const material = engine::Material::create();
    auto const program = make_fixed_function_program(bounding_box_on_top_program_options);
    program->set_depth_function_always();
    program->set_color_from_vertex();
    material->set_shader_program(program);
    assign_required_shader(objects.bounding_box_on_top_shader, job, material.get(), nullptr, default_shader_flags);
}

void create_clear_depth_shader(RendererObjects& objects, engine::JobState& job) {
    log_creation_if_missing(objects.clear_depth_shader, "Clear depth texture...\n");
    create_loaded_shader(objects.clear_depth_shader, job, "base:data/shaders/posteffects/clear1_depthtest.nlrp", nullptr, nullptr);
}

void create_light_shaders(RendererObjects& objects, MainContext& context, engine::JobState& job, std::int32_t mode_count, LightShaderGroup const& group) {
    auto const configure = [&](engine::ShaderDefineSet& defines, std::int32_t mode) {
        if (group.high_quality_shadows && engine::engine_option(engine::EngineOption::high_quality_shadows)) {
            defines.fragment.define("HQSHADOWS");
        }
        engine::add_msaa_mode_define(&defines, mode);
        if (group.volumes != nullptr) {
            defines.geometry.define("PP_NEW_SPOTLIGHT_RENDERING");
        }
        defines.fragment.define("DEFERRED_COMPRESSED_NORMALS");
        defines.fragment.define("PP_NL3D_HYBRID_LIGHTING");
    };
    auto const source = loaded_shader_source(job, group.shader_path);
    if (group.volumes != nullptr) {
        auto& volumes = context.*group.volumes;
        log_creation_if_missing(volumes[0].shader, group.message);
        for (std::int32_t mode = 0; mode < mode_count; ++mode) {
            auto& volume = volumes[static_cast<std::size_t>(mode)];
            volume.clear();
            std::shared_ptr<engine::Shader> shader;
            create_source_shader(shader, job, source, group.flags, [&](engine::ShaderDefineSet& defines) { configure(defines, mode); });
            volume.build_frustum(&shader, group.inside);
        }
        return;
    }
    auto& shaders = objects.*group.shaders;
    log_creation_if_missing(shaders[0], group.message);
    for (std::int32_t mode = 0; mode < mode_count; ++mode) {
        create_source_shader(shaders[static_cast<std::size_t>(mode)], job, source, group.flags,
                             [&](engine::ShaderDefineSet& defines) { configure(defines, mode); });
    }
}

void create_fog_shader(std::shared_ptr<engine::Shader>& target, engine::JobState& job, engine::ShaderSource const& source, std::int32_t mode) {
    create_source_shader(target, job, source, default_shader_flags, [&](engine::ShaderDefineSet& defines) {
        defines.fragment.define("KILL_FOG_WHEN_TOO_LOW");
        engine::add_msaa_mode_define(&defines, mode);
    });
}

void create_fog_shaders(RendererObjects& objects, engine::JobState& job, bool single_mode) {
    log_creation_if_missing(objects.fog_shaders[0], "Deferred fog...\n");
    auto const source = loaded_shader_source(job, "base:data/shaders/deferred/fog.nlrp");
    create_fog_shader(objects.fog_shaders[0], job, source, 0);
    if (single_mode) {
        return;
    }
    create_fog_shader(objects.fog_shaders[1], job, source, 1);
    create_fog_shader(objects.fog_shaders[2], job, source, 2);
}

void create_cube_fog_shaders(RendererObjects& objects, engine::JobState& job, std::int32_t mode_count) {
    log_creation_if_missing(objects.cube_fog_shaders[0], "Deferred cube fog...\n");
    auto const source = loaded_shader_source(job, "base:data/shaders/deferred/groundfog.nlrp");
    for (std::int32_t mode = 0; mode < mode_count; ++mode) {
        create_source_shader(objects.cube_fog_shaders[static_cast<std::size_t>(mode)], job, source, default_shader_flags,
                             [&](engine::ShaderDefineSet& defines) {
                                 defines.fragment.define("KILL_FOG_WHEN_TOO_LOW");
                                 defines.vertex.define("CUBE");
                                 defines.fragment.define("CUBE");
                                 engine::add_msaa_mode_define(&defines, mode);
                             });
    }
}

void create_ground_fog_shader(std::shared_ptr<engine::Shader>& target, engine::JobState& job, engine::ShaderSource const& source, std::int32_t mode) {
    create_source_shader(target, job, source, default_shader_flags, [&](engine::ShaderDefineSet& defines) { engine::add_msaa_mode_define(&defines, mode); });
}

void create_ground_fog_shaders(RendererObjects& objects, engine::JobState& job, bool single_mode) {
    log_creation_if_missing(objects.ground_fog_shaders[0], "Deferred ground fog...\n");
    auto const source = loaded_shader_source(job, "base:data/shaders/deferred/groundfog.nlrp");
    create_ground_fog_shader(objects.ground_fog_shaders[0], job, source, 0);
    if (single_mode) {
        return;
    }
    create_ground_fog_shader(objects.ground_fog_shaders[1], job, source, 1);
    create_ground_fog_shader(objects.ground_fog_shaders[2], job, source, 2);
}

}

std::optional<ToneMappingVariant> Main::tone_mapping_variant(std::int32_t mode) const {
    switch (mode) {
    case 0:
        return ToneMappingVariant{.define = "NO_MSAA", .message = "Deferred tone mapping...\n"};
    case 1:
        if (!antialiasing_modes_supported[0]) {
            return std::nullopt;
        }
        return ToneMappingVariant{.define = "MSAA_2X", .message = "Deferred tone mapping MSAA 2X...\n"};
    case 2:
        if (!antialiasing_modes_supported[1]) {
            return std::nullopt;
        }
        return ToneMappingVariant{.define = "MSAA_4X", .message = "Deferred tone mapping MSAA 4X...\n"};
    case 3:
        if (!antialiasing_modes_supported[2]) {
            return std::nullopt;
        }
        return ToneMappingVariant{.define = "MSAA_8X", .message = "Deferred tone mapping MSAA 8X...\n"};
    case 4:
        if (!antialiasing_supported()) {
            return std::nullopt;
        }
        return ToneMappingVariant{.define = "MSAA_1X_SPECIAL", .message = "Deferred tone mapping MSAA 1X special...\n"};
    default:
        engine::throw_runtime_exception("unknown msaa mode");
    }
}

void Main::create_motion_vector_shader(std::shared_ptr<engine::Shader>& target, engine::JobState& job, char const* message, char const* shader_path) {
    engine::ShaderDefineSet const defines;
    log_creation_if_missing(target, message);
    create_loaded_shader(target, job, shader_path, &defines, &defines);
}

void Main::apply_shadow_settings(bool head_mounted) {
    auto const quality = std::min<std::int32_t>(mutable_settings()->shadow_quality, MAXIMUM_SHADOW_QUALITY);
    engine::set_engine_value(7, quality);
    auto const shadows = quality != 0;
    sun_shadows_enabled = shadows;
    sun_shadows_allowed = shadows;
    sun_shadows_active = shadows;
    engine::set_engine_option(engine::EngineOption::high_quality_shadows, quality > 3);
    engine::set_engine_option(engine::EngineOption::spot_light_shadows, sun_shadows_enabled && sun_shadows_active);
    engine::set_engine_option(engine::EngineOption::z_feather, true);
    engine::set_engine_option(engine::EngineOption::sun_shafts, mutable_settings()->sun_shafts);
    engine::set_engine_option(engine::EngineOption::ambient_occlusion,head_mounted ? mutable_settings()->ssao_vr : mutable_settings()->ssao);
}

void Main::create_sun_ignore_shadows_shaders(engine::JobState& job, engine::ShaderSource const& source, std::int32_t mode_count, bool flipped) {
    auto& shaders = renderer_objects.sun_ignore_shadows_shaders;
    log_creation_if_missing(shaders[0], "Deferred sun ignore shadows...\n");
    for (std::int32_t mode = 0; mode < mode_count; ++mode) {
        create_sun_shader(shaders[static_cast<std::size_t>(mode)], job, source, [&](engine::ShaderDefineSet& defines) {
            if (!sun_shadows_enabled) {
                defines.fragment.define("AMBIENT_MASK_ALL");
            }
            defines.vertex.define("WITH_AOMAP");
            defines.fragment.define("WITH_AOMAP");
            if (flipped) {
                defines.fragment.define("UPPER_LEFT_SCREENTEX");
            }
            defines.fragment.define("PP_NL3D_HYBRID_LIGHTING");
            defines.fragment.define("RAYLEIGH_SCATTERING");
            defines.vertex.define("RAYLEIGH_SCATTERING");
            engine::add_msaa_mode_define(&defines, mode);
            if (engine::RenderOptions::instance().separate_emission) {
                defines.vertex.define("SEPARATE_EMISSION");
                defines.fragment.define("SEPARATE_EMISSION");
            }
            defines.fragment.define("DEFERRED_COMPRESSED_NORMALS");
        });
    }
}

void Main::create_sun_without_shadows_shaders(engine::JobState& job, engine::ShaderSource const& source, std::int32_t mode_count, bool flipped) {
    auto& shaders = renderer_objects.sun_without_shadows_shaders;
    log_creation_if_missing(shaders[0], "Deferred sun without shadows...\n");
    for (std::int32_t mode = 0; mode < mode_count; ++mode) {
        create_sun_shader(shaders[static_cast<std::size_t>(mode)], job, source, [&](engine::ShaderDefineSet& defines) {
            if (!sun_shadows_enabled) {
                defines.fragment.define("AMBIENT_MASK_ALL");
            }
            defines.vertex.define("NOSHADOWS");
            if (flipped) {
                defines.fragment.define("UPPER_LEFT_SCREENTEX");
            }
            defines.fragment.define("PP_NL3D_HYBRID_LIGHTING");
            defines.fragment.define("RAYLEIGH_SCATTERING");
            defines.vertex.define("RAYLEIGH_SCATTERING");
            engine::add_msaa_mode_define(&defines, mode);
            if (engine::RenderOptions::instance().separate_emission) {
                defines.vertex.define("SEPARATE_EMISSION");
                defines.fragment.define("SEPARATE_EMISSION");
            }
            defines.fragment.define("DEFERRED_COMPRESSED_NORMALS");
        });
    }
}

void Main::create_sun_with_shadows_shaders(engine::JobState& job, engine::ShaderSource const& source, std::int32_t mode_count, bool flipped) {
    auto& shaders = renderer_objects.sun_with_shadows_shaders;
    log_creation_if_missing(shaders[0][0], "Deferred sun with shadows...\n");
    for (auto const caustics : {false, true}) {
        for (std::int32_t mode = 0; mode < mode_count; ++mode) {
            create_sun_shader(shaders[static_cast<std::size_t>(mode)][caustics ? 1 : 0], job, source, [&](engine::ShaderDefineSet& defines) {
                if (engine::engine_option(engine::EngineOption::high_quality_shadows)) {
                    defines.fragment.define("HQSHADOWS");
                }
                defines.vertex.define("SHADOWS");
                defines.fragment.define("SHADOWS");
                if (flipped) {
                    defines.fragment.define("UPPER_LEFT_SCREENTEX");
                }
                defines.vertex.define("WITH_AOMAP");
                defines.fragment.define("WITH_AOMAP");
                defines.fragment.define("PP_NL3D_HYBRID_LIGHTING");
                defines.vertex.define("NEW_SHADOWS");
                defines.fragment.define("NEW_SHADOWS");
                defines.fragment.define_with_value("N_SHADOWS_ROT_DISC_TEX_SIZE", std::to_string(ROTATION_DISC_SIZE));
                defines.fragment.define("RAYLEIGH_SCATTERING");
                defines.vertex.define("RAYLEIGH_SCATTERING");
                engine::add_msaa_mode_define(&defines, mode);
                if (caustics) {
                    defines.vertex.define("CAUSTICS");
                    defines.fragment.define("CAUSTICS");
                }
                defines.fragment.define("TRANSLUCENT_HACK");
                if (engine::RenderOptions::instance().separate_emission) {
                    defines.vertex.define("SEPARATE_EMISSION");
                    defines.fragment.define("SEPARATE_EMISSION");
                }
                defines.fragment.define("DEFERRED_COMPRESSED_NORMALS");
            });
        }
    }
}

void Main::create_tone_mapping_shaders(engine::JobState& job) {
    auto& shaders = renderer_objects.tone_mapping_shaders;
    for (std::int32_t mode = 0; mode < TONE_MAPPING_MODE_COUNT; ++mode) {
        engine::ShaderDefineSet defines;
        defines.fragment.define("HAS_MOTIONVEC_MODULUS_IN_ALPHA");
        auto const variant = tone_mapping_variant(mode);
        if (!variant) {
            continue;
        }
        defines.fragment.define(variant->define);
        auto& target = shaders[static_cast<std::size_t>(mode)];
        log_creation_if_missing(target, variant->message);
        create_loaded_shader(target, job, "base:data/shaders/deferred/tonemapping.nlrp", &defines, &defines);
    }
}

void Main::create_sample_count_shaders(engine::JobState& job) {
    auto& objects = renderer_objects;
    for (std::int32_t index = 0; index < SAMPLE_COUNT_MODE_COUNT; ++index) {
        engine::ShaderDefineSet defines;
        auto const define = sample_count_define(index + 1);
        if (!define) {
            continue;
        }
        defines.fragment.define(*define);
        auto const slot = static_cast<std::size_t>(index);
        log_creation_if_missing(objects.resolve_depth_shaders[slot], RESOLVE_DEPTH_MESSAGES[slot]);
        create_loaded_shader(objects.resolve_depth_shaders[slot], job, "base:data/shaders/deferred/resolvedepth.nlrp", nullptr, &defines);
        log_creation_if_missing(objects.msaa_edge_detection_shaders[slot], MSAA_EDGE_DETECTION_MESSAGES[slot]);
        create_loaded_shader(objects.msaa_edge_detection_shaders[slot], job, "base:data/shaders/deferred/detectmsaaedge.nlrp", nullptr, &defines);
    }
}

void MainContext::create_global_materials(engine::JobState& job) {
    auto& shaders = global_material_shaders;
    create_test_texture_shader(shaders, job);
    create_copy_shader(shaders.copy_depth_shader, job, "base:data/shaders/deferred/copydepth.nlrp");
    create_copy_shader(shaders.clear_forward_alpha_shader, job, "base:data/shaders/posteffects/clear1_forwardalpha.nlrp");
}

void Main::create_renderer_objects() {
    engine::JobState job;
    auto* const display = engine::head_mounted_display();
    engine::recreate_water_render_helper();
    apply_shadow_settings(display != nullptr);
    engine::create_light_attenuation_texture();
    log_creation("Create global materials...\n");
    context->create_global_materials(job);
    create_vr_dot_shader(renderer_objects, job);
    create_light_halo_shader(renderer_objects, job);
    load_halo_texture(renderer_objects, job);
    create_bounding_box_shader(renderer_objects, job);
    create_bounding_box_on_top_shader(renderer_objects, job);
    create_clear_depth_shader(renderer_objects, job);
    auto const single_mode = !antialiasing_supported();
    auto const mode_count = single_mode ? 1 : 3;
    auto const sun_source = loaded_shader_source(job, "base:data/shaders/deferred/sun.nlrp");
    auto const flipped = engine::screen_texture_flipped();
    create_sun_ignore_shadows_shaders(job, sun_source, mode_count, flipped);
    create_sun_without_shadows_shaders(job, sun_source, mode_count, flipped);
    shadow_rotation_disc_texture = engine::create_rotation_disc_texture(ROTATION_DISC_SIZE, ROTATION_DISC_SIZE, 0.0f, std::numbers::pi_v<float> / 2.0f);
    create_sun_with_shadows_shaders(job, sun_source, mode_count, flipped);
    for (auto const& group : LIGHT_SHADER_GROUPS) {
        create_light_shaders(renderer_objects, *context, job, mode_count, group);
    }
    auto const decal_source = loaded_shader_source(job, "base:data/shaders/decals/decals.nlrp");
    for (std::int32_t mode = 0; mode < mode_count; ++mode) {
        auto& volumes = context->projected_decal_volumes[static_cast<std::size_t>(mode)];
        for (auto const inside : {false, true}) {
            auto& volume = volumes[inside ? 1 : 0];
            volume.clear();
            std::shared_ptr<engine::Shader> shader;
            create_source_shader(shader, job, decal_source, engine::ShaderFlag{}, [&](engine::ShaderDefineSet& defines) {
                if (inside) {
                    defines.vertex.define("INSIDE_CUBE");
                }
                defines.fragment.define("DEFERRED_COMPRESSED_NORMALS");
                engine::add_msaa_mode_define(&defines, mode);
            });
            volume.build(&shader, inside);
        }
    }
    create_fog_shaders(renderer_objects, job, single_mode);
    create_cube_fog_shaders(renderer_objects, job, mode_count);
    create_ground_fog_shaders(renderer_objects, job, single_mode);
    create_tone_mapping_shaders(job);
    create_motion_vector_shader(renderer_objects.static_motion_vectors_shader, job, "Deferred compute static motion vecs...\n",
                                "base:data/shaders/taa/compute_static_motionvecs.nlrp");
    create_motion_vector_shader(renderer_objects.motion_vector_modulus_shader, job, "Deferred compute motion vec modulus...\n",
                                "base:data/shaders/taa/compute_motionvec_modulus.nlrp");
    create_sample_count_shaders(job);
    context->occlusion_queries.create_renderer_objects(job);
    build_point_light_volumes(0);
    if (!single_mode) {
        build_point_light_volumes(1);
        build_point_light_volumes(2);
    }
    recreate_caustics_manager(job);
    recreate_particle_lighting();
    renderer_objects_created = true;
    resize_render_targets();
    log_creation("Spot Volume Helper...\n");
    recreate_spot_volume_helper(job);
    log_creation("...Spot Volume Helper\n");
    log_creation("...Done creating renderer objects\n");
}

}
