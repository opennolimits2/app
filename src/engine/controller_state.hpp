#pragma once

#include "engine/controller_stick.hpp"
#include "engine/spin_lock.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {

struct Thread;

struct ControllerAxes {
    ControllerStick left_stick;
    ControllerStick right_stick;
    float left_trigger = 0;
    float right_trigger = 0;
};

struct ControllerState {
    ControllerAxes axes;
    std::array<std::uint16_t, 5> button_masks{};
};

}
