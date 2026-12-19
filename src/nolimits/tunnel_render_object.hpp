#pragma once

#include "engine/occlusion_culling.hpp"
#include "engine/render_object.hpp"

namespace engine {
struct Model;
struct Octree;
}

namespace nolimits {
struct TunnelRenderObject : engine::RenderObject {
    TunnelRenderObject();
    ~TunnelRenderObject() override;
    void on_inserted_into_octree(engine::Octree* octree) override;
    void on_removed_from_octree(engine::Octree* octree) override;

    engine::OccluderMeshList occluder_meshes;

    void build_occluder_meshes(engine::Model const* model);
};
}
