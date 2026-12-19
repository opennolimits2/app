#pragma once

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "nolimits/support_rail_connector_shape.hpp"

namespace engine {
struct JobState;
}

namespace nolimits {

struct FinalRenderCreateRascInput;

void recompute_shape_horizontal_clamp(RecomputeShapeClampMatrix const& captures, engine::JobState* context,
                                      FinalRenderCreateRascInput* input);
void recompute_shape_dive_vertical_clamp(RecomputeShapeSizeFlagMatrix const& captures, engine::JobState* context,
                                         FinalRenderCreateRascInput* input);

void recompute_shape_dive_horizontal_clamp(RecomputeShapeSizeFlagMatrix const& captures, engine::JobState* context,
                                           FinalRenderCreateRascInput* input);

}
