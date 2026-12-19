#include "nolimits/track_segment_build_context.hpp"

#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transfer_table_special_track.hpp"

namespace nolimits {
SwitchTrackSpecialTrack const* TrackSegmentBuildContext::previous_switch_track() const {
    auto const* const special_track = previous_connection.special_track;
    if (special_track == nullptr) {
        return nullptr;
    }
    return special_track->as_switch_track();
}

SwitchTrackSpecialTrack const* TrackSegmentBuildContext::next_switch_track() const {
    auto const* const special_track = next_connection.special_track;
    if (special_track == nullptr) {
        return nullptr;
    }
    return special_track->as_switch_track();
}

void const* TrackSegmentBuildContext::previous_special_track_virtual_11() const {
    auto const* const special_track = previous_connection.special_track;
    if (special_track == nullptr) {
        return nullptr;
    }
    return special_track->as_transfer_table_special_track();
}

void const* TrackSegmentBuildContext::next_special_track_virtual_11() const {
    auto const* const special_track = next_connection.special_track;
    if (special_track == nullptr) {
        return nullptr;
    }
    return special_track->as_transfer_table_special_track();
}

TubeFlag TrackSegmentBuildContext::end_flags() const {
    auto flags = previous_slot == current_slot ? TubeFlag::spine : TubeFlag::spine | TubeFlag::start_cap;
    return next_slot == current_slot ? flags : (flags | TubeFlag::end_cap);
}
}
