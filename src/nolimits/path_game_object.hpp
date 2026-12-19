#pragma once

#include "engine/entity_message_user_defined.hpp"
#include "nolimits/final_render_static_lod_object1.hpp"

namespace nolimits {

struct PathGameObject : FinalRenderStaticLODObject1 {
    bool handle_message(void* raw_message) override;
};

void const* path_game_object_query_identifier();

}
