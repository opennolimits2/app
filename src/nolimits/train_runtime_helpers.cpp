#include "nolimits/train.hpp"

#include "engine/game_object.hpp"
#include "engine/matrix.hpp"
#include "engine/moving_camera_object.hpp"
#include "engine/node.hpp"
#include "nolimits/car.hpp"
#include "nolimits/rc_sound.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
}

float millibels_to_gain(std::int32_t millibels) {
    if (millibels >= 0) {
        return 1.0f;
    }
    if (static_cast<std::uint32_t>(millibels) < static_cast<std::uint32_t>(-9999)) {
        return 0.0f;
    }
    auto const decibels = static_cast<float>(millibels) / 2000.0f;
    return static_cast<float>(std::pow(10.0, static_cast<double>(decibels)));
}
}

