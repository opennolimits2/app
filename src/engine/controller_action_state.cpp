#include "engine/controller_action_state.hpp"

namespace engine {
void ControllerActionState::reset() {
    previous_action_bits = 0;
    action_bits = 0;
    axes = {};
}
}
