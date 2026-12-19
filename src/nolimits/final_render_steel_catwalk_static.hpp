#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/occlusion_culling.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_level_of_detail.hpp"
#include "nolimits/final_render_static_lod_object2.hpp"
#include "nolimits/segment_mesh.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
struct FinalRenderSteelCatwalkStatic : FinalRenderStaticLODObject2 {
    FinalRenderSteelCatwalkStatic();
    ~FinalRenderSteelCatwalkStatic() override;
    void on_inserted_into_octree(engine::Octree* octree) override;
    void on_removed_from_octree(engine::Octree* octree) override;

    engine::OccluderMeshList occluder_mesh_list;

    void build(engine::JobState* job_state, SteelCatwalkSurface surface, PathTable* table, CoasterStyleSettings* settings, std::vector<SegmentQuad>* quads,
               std::uint32_t first_color, std::uint32_t second_color, bool reflective, bool builds_occluder);
};
}
