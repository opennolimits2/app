#include "engine/render_moving_object_node.hpp"

#include "engine/game_object.hpp"
#include "engine/moving_mesh_object.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_object.hpp"

#include <cstdint>

namespace engine {
RenderMovingObjectNode::RenderMovingObjectNode(RenderObject* source, Node* node, MovingMeshObjectBoxCache* new_box_cache,
                                               GameObjectFlag const* node_flags, Model* new_model, MovingObject* new_parent)
    : MovingMeshObject(node_flags, new_model, new_parent), level_of_detail_source(IntrusivePointer<RenderObject const>::retained(source)) {
    auto const* const owner = node->owner.get();
    if (owner != nullptr) {
        minimum_visible_distance = owner->minimum_distance;
        maximum_visible_distance = owner->maximum_distance;
        if (owner->hidden) {
            set_hidden(true);
        }
    } else {
        minimum_visible_distance = 0;
        maximum_visible_distance = 0;
    }
    set_affected_by_lights(!has_flag(source->flags, GameObjectFlag::unaffected_by_lights));
    set_uses_light_state_bits(has_flag(source->flags, GameObjectFlag::receives_light_state_bits));
    flags = (flags & ~GameObjectFlag::uses_blend) | (source->flags & GameObjectFlag::uses_blend);
    set_node(node, new_box_cache);
}

RenderMovingObjectNode::~RenderMovingObjectNode() = default;

void RenderMovingObjectNode::render(ViewState const* view, std::int32_t level_of_detail) {
    level_of_detail_source->render_for_owner(view, level_of_detail, this);
}

bool RenderMovingObjectNode::draw_debug_bounds(ViewState const* view, std::int32_t plane_mask, DebugDrawFlag const* mode, DynamicDraw* draw) {
    if (!has_flag(*mode, DebugDrawFlag::object_bounds)) {
        return false;
    }
    if (outside_visible_distance(*view, *this)) {
        return false;
    }
    return GameObject::draw_debug_bounds(view, plane_mask, mode, draw);
}

std::int32_t RenderMovingObjectNode::select_level_of_detail(ViewState const& view) const {
    if (outside_visible_distance(view, *parent_object)) {
        return -1;
    }
    return level_of_detail_source->select_level_of_detail_at(view, bounding_box.center);
}
}
