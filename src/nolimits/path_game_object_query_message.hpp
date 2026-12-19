#pragma once

#include "engine/entity_message_user_defined.hpp"
#include "nolimits/final_render_static_lod_object1.hpp"
#include "nolimits/final_render_static_lod_object1_create_interface.hpp"
#include "nolimits/path_game_object.hpp"

namespace nolimits {
struct PathGameObjectQueryMessage : engine::EntityMessageUserDefined {
    PathGameObject* object = nullptr;

    PathGameObjectQueryMessage();
};
}
