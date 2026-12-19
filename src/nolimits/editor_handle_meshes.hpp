#pragma once

#include "engine/file_path.hpp"
#include "nolimits/edit_object_level_of_detail_mesh.hpp"

#include <cstdint>

namespace engine {

struct JobState;

}

namespace nolimits {

EditObjectLevelOfDetailMesh* editor_ball_mesh_white(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_ball_mesh_red(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_ball_mesh_dark_red(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_ball_mesh_blue(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_ball_mesh_dark_blue(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_ball_mesh_light_blue(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_ball_mesh_pale_blue(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_ball_mesh_magenta(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_ball_mesh_purple(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_ball_mesh_brown(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_ball_mesh_ochre(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_disc_mesh_green(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_disc_mesh_lime(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_disc_mesh_white(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_disc_mesh_magenta(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_disc_mesh_purple(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_disc_hex_mesh_white(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_disc_hex_mesh_silver(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_disc_hex_mesh_gray(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_diamond_mesh_orange(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_diamond_mesh_white(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_diamond_mesh_amber(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_diamond_mesh_red(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_diamond_mesh_dark_red(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_diamond_mesh_brown(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_diamond_mesh_ochre(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_barrel_mesh_orange(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_barrel_mesh_white(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_barrel_mesh_amber(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_plug_mesh_blue(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_plug_mesh_white(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_plug_mesh_pale_blue(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_socket_mesh_blue(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_socket_mesh_white(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_socket_mesh_pale_blue(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_cone_mesh_green(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_cone_mesh_lime(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_cone_mesh_white(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_arrow_mesh_green(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_arrow_mesh_lime(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_separator_disc_mesh_teal(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_separator_disc_mesh_light_cyan(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_separator_disc_mesh_white(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_separator_disc_small_mesh_turquoise(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_separator_disc_small_mesh_light_cyan(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_separator_disc_small_mesh_white(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_footer_mesh_white(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_footer_mesh_silver(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_footer_mesh_gray(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_footer_wood_round_mesh_white(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_footer_wood_round_mesh_silver(engine::JobState* job);
EditObjectLevelOfDetailMesh* editor_footer_wood_round_mesh_gray(engine::JobState* job);


EditObjectLevelOfDetailMesh* load_editor_handle_mesh(engine::JobState* job, std::uint32_t slot_index, std::int32_t level_count,
                                                     char const* const* model_paths, float const* distances, std::uint32_t forced_level,
                                                     std::uint32_t color, char const* material_name, std::uint8_t material_index);

}
