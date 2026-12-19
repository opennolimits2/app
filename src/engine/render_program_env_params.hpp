#pragma once

#include "engine/env_param.hpp"
#include "engine/render_program_environment.hpp"
#include "engine/shader_defines.hpp"
#include "engine/universal_render_program.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace engine {
struct FrameRenderHelper;

struct RenderProgramEnvParams {
    EnvParam vertex_fog;
    EnvParam vertex_time;
    EnvParam fragment_fog;
    EnvParam fragment_window_to_screen_tex_coords;
    EnvParam vertex_entity_position;
    EnvParam vertex_model_matrix;
    EnvParam vertex_model_inverted_transpose_matrix;
    EnvParam vertex_previous_frame_view_projection_matrix;
    EnvParam vertex_plant;
    EnvParam vertex_plant_instanced;
    EnvParam vertex_plant_wave;
    EnvParam vertex_tree_it_wind;
    EnvParam object_scale;
    EnvParam deform_vertices_lod_scale;
    EnvParam deform_vertices_lod_scale_instanced;
    EnvParam color_wave;
    EnvParam alpha_wave;
    EnvParam entity_color;
    EnvParam entity_color_linear_rgb_to_gamma;
    EnvParam linear_entity_color;
    EnvParam world_to_eye_matrix;
    EnvParam vertex_constant_lighting_diffuse;
    EnvParam fragment_constant_lighting_diffuse;
    EnvParam vertex_constant_lighting_ambient;
    EnvParam fragment_constant_lighting_ambient;
    EnvParam vertex_current_light_position;
    EnvParam vertex_current_light_spot_direction;
    EnvParam fragment_current_light_position;
    EnvParam fragment_first_extra_light_position;
    EnvParam fragment_second_extra_light_position;
    EnvParam fragment_current_light_spot_direction;
    EnvParam fragment_first_extra_light_spot_direction;
    EnvParam fragment_second_extra_light_spot_direction;
    EnvParam fragment_current_light_diffuse;
    EnvParam fragment_first_extra_light_diffuse;
    EnvParam fragment_second_extra_light_diffuse;
    EnvParam fragment_current_light_special_attenuation;
    EnvParam fragment_first_extra_light_special_attenuation;
    EnvParam fragment_second_extra_light_special_attenuation;
    EnvParam vertex_ground_fog_plane;
    EnvParam fragment_ground_fog_plane;
    EnvParam vertex_ground_fog;
    EnvParam fragment_ground_fog;
    EnvParam eye_z_to_normalized;
    EnvParam depth_buffer_to_eye_z;
    std::array<EnvParam, 16> entity_colors;
    std::array<EnvParam, 16> entity_colors_linear_rgb_to_gamma;
    std::array<EnvParam, 16> linear_entity_colors;
    EnvParam shadow_safe_view_position;
    EnvParam bone_matrices;
    EnvParam fragment_sprite_lod;
    std::array<std::array<TexCoordModifierEnvParams, 4>, 4> tex_coord_modifiers;
    std::array<DeformVerticesEnvParams, 3> deform_vertices;
    std::uint8_t deform_vertices_stage_count = 0;

    explicit RenderProgramEnvParams(std::int32_t maximum_bone_count);
    void generate_bump_map_code(std::int32_t& fragment_index, ShaderDefines& vertex_defines, ShaderDefines& fragment_defines, bool& needs_normal,
                                bool& needs_tangent, bool& needs_bitangent, TexUnit const& unit, std::int32_t unit_index, bool first_bump_unit,
                                bool last_bump_unit, bool parallax, bool& parallax_active, std::shared_ptr<FrameRenderHelper>& water_bump_helper,
                                std::string& code, float parallax_scale);

private:
    static void describe_entity_colors(std::array<EnvParam, 16>& parameters, std::uint32_t state);
};
}
