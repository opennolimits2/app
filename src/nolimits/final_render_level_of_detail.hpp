#pragma once

#include "engine/entity_message_user_defined.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/game_object_message.hpp"
#include "engine/view_state.hpp"
#include "nolimits/final_render_moveable_object.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_static_game_object.hpp"
#include "nolimits/final_render_static_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
struct JobState;
}

namespace nolimits {

struct FinalRenderModule;
struct GameObjectRegistrationTarget;
struct PathTable;
struct SupportFooterDescription;

void const* final_render_chain_advance_identifier();

}
