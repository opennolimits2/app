#pragma once

#include "engine/occlusion_culling.hpp"
#include "nolimits/final_render_static_single_object.hpp"

namespace nolimits {
struct FinalRenderStationFloor : FinalRenderStaticSingleObject {
    FinalRenderStationFloor();
    ~FinalRenderStationFloor() override;
    void on_inserted_into_octree(engine::Octree* octree) override;
    void on_removed_from_octree(engine::Octree* octree) override;

    engine::OccluderMeshList occluders;
};
}
