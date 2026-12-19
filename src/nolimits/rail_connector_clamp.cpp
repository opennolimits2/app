#include "nolimits/rail_connector_clamp.hpp"

#include "engine/file_path.hpp"
#include "nolimits/final_render_create_rasc_input.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/track_segment_build.hpp"

namespace nolimits {

void recompute_shape_horizontal_clamp(RecomputeShapeClampMatrix const& captures, engine::JobState* context,
                                      FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coaster/rascs/bmcon0.lwo");
    input->build_rail_connector_clamp(context, &captures.matrix, &path, 1.0f, captures.band_m_style, captures.tube_spine);
}

void recompute_shape_dive_vertical_clamp(RecomputeShapeSizeFlagMatrix const& captures, engine::JobState* context,
                                         FinalRenderCreateRascInput* input) {
    captures.recompute_shape_dive_clamp(context, input, "base:data/coaster/rascs/bmcon_dive_vert_20.lwo", "base:data/coaster/rascs/bmcon_dive_vert_30.lwo", "base:data/coaster/rascs/bmcon_dive_vert_42.lwo", "base:data/coaster/rascs/bmcon_vert_20.lwo", "base:data/coaster/rascs/bmcon_vert_30.lwo", "base:data/coaster/rascs/bmcon_vert_42.lwo");
}

void recompute_shape_dive_horizontal_clamp(RecomputeShapeSizeFlagMatrix const& captures, engine::JobState* context,
                                           FinalRenderCreateRascInput* input) {
    captures.recompute_shape_dive_clamp(context, input, "base:data/coaster/rascs/bmcon_dive_horz_20.lwo", "base:data/coaster/rascs/bmcon_dive_horz_30.lwo", "base:data/coaster/rascs/bmcon_dive_horz_42.lwo", "base:data/coaster/rascs/bmcon_horz_20.lwo", "base:data/coaster/rascs/bmcon_horz_30.lwo", "base:data/coaster/rascs/bmcon_horz_42.lwo");
}
}
