#pragma once

#include "nolimits/rail_connector_clamp.hpp"

namespace nolimits {

void recompute_shape_xtrain_two_pipe_connector(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_junior_rail_connector(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_mack_launch_tie_support(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_maurer_spinning_rasc(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_zamperla_spinning_rasc(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_zamperla_junior_two_pipe_support(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_motogp_rail_connector(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_zamperla_two_tube_tie(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_gerstlauer_1200_two_tube(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_gerstlauer_modern_two_tube_bevel(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_gerstlauer_modern_three_tube_bevel(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_gerstlauer_iic_two_tube(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_gerstlauer_ac_two_tube(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_gerstlauer_800_two_tube(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_rollbob_tie_valley(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_rollbob_tie_mountain(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_int_900_two_tube(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_int_900_two_tube_second(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_schwarz_900_two_tube(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_gerstlauer_1200_three_tube(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_gerstlauer_800_three_tube(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_gerstlauer_iic_three_tube(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_gerstlauer_ac_three_tube(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_zierer_tc1200_two_tube(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_zierer_fc700_two_tube(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_zierer_esc900_two_tube(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_suspended_horizontal(RecomputeShapeMatrix const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_suspended_horizontal_second(RecomputeShapeMatrix const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);

void recompute_shape_sized_tube(RecomputeShapeValuesAndMatrix const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_special_four_dimensional_connector(RecomputeShapeMatrixCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_four_dimensional_connector_with_values(RecomputeShapeMatrixCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_double_or_single_four_dimensional_connector(RecomputeShapeFlagAndMatrix const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);

void recompute_shape_vekoma_mk1100_flange_connector(RecomputeShapeFloatAndFlag const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_vekoma_mk1100_cbeam_connector(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_vekoma_minetrain_cbeam_connector(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_flanged_tube_connector(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_four_tube_flanged_connector(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_int_900_three_tube_flanged_connector(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_int_900_four_tube_flanged_connector(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_bts_spike_dragster_flanged_connector(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_bts_spike_vertical_double_tube_connector(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_zierer_tc1200_three_tube_connector(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
void recompute_shape_zierer_tube_box_connector(RecomputeShapeNoCaptures const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);

void recompute_shape_ironhorse_tie_connector(RecomputeShapeFourMatrices const& captures, engine::JobState* context, FinalRenderCreateRascInput* input);
}
