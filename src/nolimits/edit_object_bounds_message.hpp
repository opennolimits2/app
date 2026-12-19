#pragma once

#include "engine/entity_message.hpp"
#include "engine/game_object_message.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/view_state.hpp"

namespace nolimits {
struct EditObjectBoundsMessage : engine::EntityMessage {
    engine::OrientedBoundingBox bounds;
    engine::ViewState const* view_state = nullptr;

    explicit EditObjectBoundsMessage(engine::ViewState const* view_state) : EntityMessage(engine::GameObjectMessageType::edit_object_bounds), view_state(view_state) {
    }
};
}
