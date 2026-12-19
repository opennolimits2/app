#pragma once

#include "nolimits/intamin900_track_style.hpp"
#include "nolimits/track_style.hpp"

#include <cstdint>

namespace nolimits {
struct IntaminHyperTrackStyle : Intamin900TrackStyle {
    std::int32_t plain_track_slot(Segment const* segment, std::int32_t requested) const override;

    IntaminHyperTrackStyle();
};
}
