#pragma once

#include "engine/model.hpp"
#include "nolimits/final_render_element.hpp"

namespace nolimits {
struct PathTable;
struct TrackLodMesh;

struct FinalRenderModuleElement : NLFinalRenderElement {
    void attach_lod_mesh(engine::JobState* job_state, TrackLodMesh const* lod_mesh, PathTable* table, bool apply_instancing_flags);
};
}
