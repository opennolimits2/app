#include "nolimits/track_position.hpp"

#include "engine/allege.hpp"
#include "nolimits/base_track.hpp"

#include <cstddef>

namespace nolimits {
namespace {
double wrapped_into_circuit(double coord, double upper) {
    if (coord >= upper || coord < 0) {
        return 0;
    }
    return coord;
}
}

void NLTrackPos::assign(StepCoord coord, Track const& on_track) {
    step_coord = coord;
    track = on_track;
    ASSERT(!track.empty());
}

bool NLTrackPos::is_at_or_before(StepCoord coord) const {
    if (!track.is_closed_circuit()) {
        return coord.value >= step_coord.value;
    }
    auto upper = track.base_track->upper_step_coord().value;
    auto target = wrapped_into_circuit(coord.value, upper);
    auto own = wrapped_into_circuit(step_coord.value, upper);
    auto forward_distance = target >= own ? target - own : target + (upper - own);
    return forward_distance <= upper * 0.5;
}

bool NLTrackPos::operator==(NLTrackPos const& other) const {
    if (track.base_track != other.track.base_track) {
        return false;
    }
    if (track.empty() || other.step_coord.value == step_coord.value) {
        return true;
    }
    if (!track.is_closed_circuit()) {
        return false;
    }
    auto upper = track.base_track->upper_step_coord().value;
    if (other.step_coord.value == 0 && step_coord.value == upper) {
        return true;
    }
    return other.step_coord.value == upper && step_coord.value == 0;
}
}
