#pragma once

#include "nolimits/step_coord.hpp"
#include "nolimits/track_handle.hpp"

namespace nolimits {

struct NLTrackPos {
    StepCoord step_coord;
    Track track;

    void assign(StepCoord coord, Track const& on_track);
    bool is_at_or_before(StepCoord coord) const;
    bool operator==(NLTrackPos const& other) const;
};

}
