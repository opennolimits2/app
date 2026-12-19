#pragma once

#include "engine/virtual_reality_device.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct MainMenuLayer;

enum class ActiveHand {
    none,
    first,
    second,
};

enum class GestureState {
    inactive,
    held,
    released,
};

struct MainMenuGestures {
    engine::VirtualRealityFrameFlag extra_button_bits = {};
    ActiveHand active_hand = ActiveHand::none;
    std::uint32_t first_release_time = 0;
    bool first_released = false;
    GestureState first_state = GestureState::inactive;
    std::uint32_t second_release_time = 0;
    bool second_released = false;
    GestureState second_state = GestureState::inactive;

    void update(std::uint32_t time, MainMenuLayer const* first_layer, MainMenuLayer const* second_layer);
};
}
