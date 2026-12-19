#include "engine/render_program_env_params.hpp"

#include "engine/env_param.hpp"
#include "engine/render_program_environment.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace engine {
namespace {
struct EnvParamDescription {
    EnvParam RenderProgramEnvParams::* parameter;
    char const* name;
    std::uint32_t state;
    std::int32_t register_count;
};

constexpr std::array ENV_PARAM_DESCRIPTIONS = {
    EnvParamDescription{.parameter = &RenderProgramEnvParams::vertex_fog, .name = "VP_ENV_FOG_PARAMS", .state = 37, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::vertex_time, .name = "VP_ENV_TIME", .state = 41, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_fog, .name = "FP_ENV_FOG_PARAMS", .state = 37, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_window_to_screen_tex_coords, .name = "FP_ENV_WIN_TO_SCREEN_TEX_COORDS", .state = 53, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::vertex_entity_position, .name = "VP_ENV_ENTITY_POS", .state = 3, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::vertex_model_matrix, .name = "VP_ENV_MODEL_MATRIX", .state = 4, .register_count = 3},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::vertex_model_inverted_transpose_matrix, .name = "VP_ENV_MODEL_INVERTED_TRANSPOSE_MATRIX", .state = 5, .register_count = 3},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::vertex_previous_frame_view_projection_matrix, .name = "VP_ENV_PREV_FRAME_MVP_MATRIX", .state = 6, .register_count = 4},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::vertex_plant, .name = "VP_ENV_PLANT_PARAMS", .state = 12, .register_count = 3},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::vertex_plant_instanced, .name = "VP_ENV_PLANT_INSTANCED_PARAMS", .state = 13, .register_count = 3},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::vertex_plant_wave, .name = "VP_ENV_PLANT_WAVE_PARAM", .state = 14, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::vertex_tree_it_wind, .name = "VP_ENV_TREE_IT_WIND_PARAMS", .state = 2, .register_count = 3},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::object_scale, .name = "OBJECT_SCALE", .state = 18, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::deform_vertices_lod_scale, .name = "DEFORMVERTICES_LOD_SCALE", .state = 19, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::deform_vertices_lod_scale_instanced, .name = "DEFORMVERTICES_LOD_SCALE_INSTANCED", .state = 20, .register_count = 2},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::color_wave, .name = "RGBGEN_WAVE_PARAM", .state = 51, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::alpha_wave, .name = "ALPHAGEN_WAVE_PARAM", .state = 51, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::entity_color, .name = "ENTITY_COLOR", .state = 16, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::entity_color_linear_rgb_to_gamma, .name = "ENTITY_COLOR", .state = 15, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::linear_entity_color, .name = "ENTITY_COLOR", .state = 17, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::world_to_eye_matrix, .name = "WORLDTOEYE_MATRIX3", .state = 45, .register_count = 3},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::vertex_constant_lighting_diffuse, .name = "VP_CONSTLIGHTING_PARAM_DIFFUSE", .state = 10, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_constant_lighting_diffuse, .name = "FP_COLORGEN_CONSTLIGHTING_PARAM_DIFFUSE_LIGHT", .state = 10, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::vertex_constant_lighting_ambient, .name = "VP_CONSTLIGHTING_PARAM_AMBIENT", .state = 11, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_constant_lighting_ambient, .name = "FP_COLORGEN_CONSTLIGHTING_PARAM_AMBIENT_LIGHT", .state = 11, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::vertex_current_light_position, .name = "VP_CURLIGHT_POS", .state = 25, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::vertex_current_light_spot_direction, .name = "VP_CURLIGHT_SPOTDIRECTION", .state = 27, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_current_light_position, .name = "FP_COLORGEN_PARAM_CURLIGHT_POS", .state = 25, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_first_extra_light_position, .name = "FP_COLORGEN_PARAM_CURLIGHTP1_POS", .state = 30, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_second_extra_light_position, .name = "FP_COLORGEN_PARAM_CURLIGHTP2_POS", .state = 34, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_current_light_spot_direction, .name = "FP_COLORGEN_PARAM_CURLIGHT_SPOTDIRECTION", .state = 27, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_first_extra_light_spot_direction, .name = "FP_COLORGEN_PARAM_CURLIGHTP1_SPOTDIRECTION", .state = 31, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_second_extra_light_spot_direction, .name = "FP_COLORGEN_PARAM_CURLIGHTP2_SPOTDIRECTION", .state = 35, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_current_light_diffuse, .name = "FP_COLORGEN_PARAM_CURLIGHT_DIFFUSE", .state = 26, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_first_extra_light_diffuse, .name = "FP_COLORGEN_PARAM_CURLIGHTP1_DIFFUSE", .state = 29, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_second_extra_light_diffuse, .name = "FP_COLORGEN_PARAM_CURLIGHTP2_DIFFUSE", .state = 33, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_current_light_special_attenuation, .name = "FP_COLORGEN_PARAM_CURLIGHT_SPECIAL_ATTENUATION", .state = 28, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_first_extra_light_special_attenuation, .name = "FP_COLORGEN_PARAM_CURLIGHTP1_SPECIAL_ATTENUATION", .state = 32, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_second_extra_light_special_attenuation, .name = "FP_COLORGEN_PARAM_CURLIGHTP2_SPECIAL_ATTENUATION", .state = 36, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::vertex_ground_fog_plane, .name = "VP_ENV_GROUNDFOG_PLANE", .state = 39, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_ground_fog_plane, .name = "FP_ENV_GROUNDFOG_PLANE", .state = 39, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::vertex_ground_fog, .name = "VP_ENV_GROUNDFOG_PARAMS", .state = 38, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_ground_fog, .name = "FP_ENV_GROUNDFOG_PARAMS", .state = 38, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::eye_z_to_normalized, .name = "EYE_Z_TO_NORM_PARAM", .state = 50, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::depth_buffer_to_eye_z, .name = "DEPTHBUF_TO_EYE_Z_PARAM", .state = 48, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::shadow_safe_view_position, .name = "GLOBAL_SPECIAL_SHADOW_SAFE_VIEWPOS", .state = 52, .register_count = 1},
    EnvParamDescription{.parameter = &RenderProgramEnvParams::fragment_sprite_lod, .name = "FP_ENV_SPRITE_LOD", .state = 8, .register_count = 1},
};

constexpr std::uint32_t autosprite_state = 7;

constexpr std::uint32_t no_state = 0;
}

void RenderProgramEnvParams::describe_entity_colors(std::array<EnvParam, 16>& parameters, std::uint32_t state) {
    for (std::size_t index = 0; index < parameters.size(); ++index) {
        parameters[index].describe("ENTITY_COLOR", state, 1, static_cast<std::int32_t>(index));
    }
}

RenderProgramEnvParams::RenderProgramEnvParams(std::int32_t maximum_bone_count) {
    for (auto const& description : ENV_PARAM_DESCRIPTIONS) {
        (this->*description.parameter).describe(description.name, description.state, description.register_count, -1);
    }
    describe_entity_colors(entity_colors, 16u);
    describe_entity_colors(entity_colors_linear_rgb_to_gamma, 15u);
    describe_entity_colors(linear_entity_colors, 17u);
    bone_matrices.describe("BONE_MATRICES", no_state, maximum_bone_count * 3, -1);
    deform_vertices[0].autosprite.describe("DEFORMVERTICES1_AUTOSPRITE1_PARAMS", autosprite_state, 2, -1);
}
}
