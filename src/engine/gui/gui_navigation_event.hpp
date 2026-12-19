#pragma once

#include <cstddef>
#include <cstdint>

namespace engine {
struct ControllerActionState;
}

namespace engine::gui {
enum class NavigationCommand {
    select = 1,
    cancel,
    context,
    next,
    previous,
    up,
    down,
    left,
    right,
    stick,
    stick_step,
};

enum class NavigationPressState {
    released,
    pressed,
    repeated,
};

struct NavigationEvent {
    float direction_x = 0.0f;
    float direction_y = 0.0f;
    float angle = 0.0f;
    float magnitude = 0.0f;
    NavigationCommand command = NavigationCommand::select;
    NavigationPressState pressed = NavigationPressState::released;
    bool stick_active = false;
    bool second_active = false;
};

void apply_action_buttons(ControllerActionState const* actions, NavigationEvent* navigation);
}
