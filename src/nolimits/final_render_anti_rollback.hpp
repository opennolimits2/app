#pragma once

#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_static_lod_object2.hpp"

namespace nolimits {
struct FinalRenderAntiRollback : FinalRenderStaticLODObject2 {
    void build(engine::JobState* context, PathTable* table, NLCoaster* coaster, Track const* track, NLSection const* section, double from_distance,
               double to_distance, CoasterStyleSettings* settings, bool overridden, ChainParameters const* chain_parameters);
};
}
