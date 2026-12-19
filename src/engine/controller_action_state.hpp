#pragma once

#include <array>
#include <cstdint>

namespace engine {
struct ControllerActionState {
    std::array<float, 8> axes{};
    std::uint16_t action_bits = 0;
    std::uint16_t previous_action_bits = 0;

    void reset();
};
}
