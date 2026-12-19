#pragma once

#include "engine/game_object.hpp"

#include <cstdint>

namespace nolimits {
struct EditObjectPickBlock {
    double distance = 0.0;
    std::int64_t index = 0;
    float depth_offset = 0.0f;
    bool picks_object = false;
    bool pick_disabled = false;

    bool entry_selected(std::uint32_t render_layers, std::uint32_t entry_layers) const;
};
}
