#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/moving_mesh_object.hpp"
#include "engine/moving_mesh_object_box_cache.hpp"
#include "engine/render_object.hpp"
#include "engine/view_state.hpp"

#include <cstdint>

namespace engine {
struct RenderMovingObjectNode : MovingMeshObject {
    RenderMovingObjectNode(RenderObject* source, Node* node, MovingMeshObjectBoxCache* new_box_cache, GameObjectFlag const* node_flags,
                           Model* new_model, MovingObject* new_parent);
    ~RenderMovingObjectNode() override;
    std::int32_t select_level_of_detail(ViewState const& view) const override;
    void render(ViewState const* view, std::int32_t level_of_detail) override;
    bool draw_debug_bounds(ViewState const* view, std::int32_t plane_mask, DebugDrawFlag const* mode, DynamicDraw* draw) override;

    IntrusivePointer<RenderObject const> level_of_detail_source;
};
}
