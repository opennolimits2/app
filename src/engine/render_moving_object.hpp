#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/moving_mesh_object.hpp"
#include "engine/moving_mesh_object_box_cache.hpp"
#include "engine/ref_object.hpp"
#include "engine/render_object.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/view_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

struct DynamicDraw;
struct JobState;

struct RenderMovingObjectEntry {
    IntrusivePointer<RenderObject> render_object;
    IntrusivePointer<MeshBase> mesh;
    IntrusivePointer<MovingMeshObjectBoxCache> box_cache;

    RenderMovingObjectEntry() = default;
    RenderMovingObjectEntry(RenderMovingObjectEntry const&) = default;
    RenderMovingObjectEntry& operator=(RenderMovingObjectEntry const&) = default;
};

struct RenderMovingObjectData : RefObject {
    RenderMovingObjectData(JobState& job, ShaderFlag const* shader_flags, GameObjectFlag const* object_flags, Model* model_to_wrap);
    ~RenderMovingObjectData() override;

    IntrusivePointer<Model> model;
    std::vector<RenderMovingObjectEntry> entries;
    GameObjectFlag flags{};

    MovingMeshObjectBoxCache* acquire_box_cache(MeshBase* mesh);
    RenderMovingObjectEntry const* find_entry(RefObject const* key) const;
};

struct RenderMovingObject : MovingMeshObject {
    RenderMovingObject(JobState& job, ShaderFlag const* shader_flags, GameObjectFlag const* object_flags, Model* model);
    explicit RenderMovingObject(RenderMovingObjectData* source);
    ~RenderMovingObject() override;

    IntrusivePointer<RenderMovingObjectData> data;
    IntrusivePointer<RenderObject const> level_of_detail_source;

    IntrusivePointer<RefObject> clone() const;
    void build_nodes();
    std::int32_t select_level_of_detail(ViewState const& view) const override;
    void render(ViewState const* view, std::int32_t level_of_detail) override;
    bool draw_debug_bounds(ViewState const* view, std::int32_t plane_mask, DebugDrawFlag const* mode, DynamicDraw* draw) override;
};

}
