#pragma once

#include "engine/matrix.hpp"
#include "nolimits/track_trigger.hpp"

#include <cstdint>

namespace nolimits {
struct SpecialTrackConnection {
    engine::Matrix4x3rm<double> frame;
    BaseTrack* track = nullptr;
    std::int32_t branch = -1;
    bool connection_selected = false;
    bool special_lane = false;

    bool is_selected() const;
};
}
