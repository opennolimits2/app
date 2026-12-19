#pragma once

#include "nolimits/final_render_static_lod_object2.hpp"

namespace nolimits {
struct FinalRenderStationGateObject : FinalRenderStaticLODObject2 {
    void build(engine::JobState* job_state, PathTable* table, CoasterStyleSettings* settings, CreationMesh* first, CreationMesh* second);
};
}
