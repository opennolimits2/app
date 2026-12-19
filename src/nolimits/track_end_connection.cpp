#include "nolimits/track_end_connection.hpp"

#include "engine/allege.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/branch_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_fork_special_track.hpp"
#include "nolimits/switch_track_merge_special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"

namespace nolimits {
template <typename SwitchTrack>
SwitchTrack const* Track::shifting_switch_track() const {
    auto const* const branch = branch_track();
    if (branch == nullptr) {
        return nullptr;
    }
    auto const* const special_track = branch->special_track;
    if (special_track == nullptr) {
        return nullptr;
    }
    auto const* const switch_track = dynamic_cast<SwitchTrack const*>(special_track);
    if (switch_track == nullptr) {
        return nullptr;
    }
    if (switch_track->owner_coaster == nullptr) {
        return nullptr;
    }
    if (switch_track->motion != SwitchMotion::shift) {
        return nullptr;
    }
    return switch_track;
}

bool TrackEndConnection::is_open() const {
    if (special_track == nullptr) {
        return false;
    }
    if (custom_previous_connection_index != -1) {
        auto const branch = special_track->next_connection_branch(custom_previous_connection_index);
        if (branch == -1) {
            return true;
        }
        return special_track->track_at(branch)->movable_branch;
    }
    if (custom_next_connection_index != -1) {
        auto const branch = special_track->previous_connection_branch(custom_next_connection_index);
        if (branch == -1) {
            return true;
        }
        return special_track->track_at(branch)->movable_branch;
    }
    if (next_branch_index != -1) {
        return special_track->track_at(next_branch_index)->movable_branch;
    }
    if (previous_branch_index != -1) {
        return special_track->track_at(previous_branch_index)->movable_branch;
    }
    ASSERT(false);
}

void Track::end_skews(double* start_skew, double* end_skew) const {
    *start_skew = 0;
    *end_skew = 0;
    if (base_track == nullptr) {
        return;
    }
    if (auto const* const merge = shifting_switch_track<SwitchTrackMergeSpecialTrack>()) {
        auto const& track_style = *merge->owner_coaster->style->track_style;
        auto const one_sided = track_style.special_tracks.switch_one_sided_angle;
        auto const two_sided = track_style.special_tracks.switch_two_sided_angle;
        auto const index = branch_index();
        if (merge->mirrored == SwitchTrackSides::straight_and_right) {
            if (merge->second_branch_index == index) {
                *start_skew = -one_sided;
            } else if (merge->second_connection_index == index) {
                *end_skew = -one_sided;
            }
        } else if (merge->mirrored == SwitchTrackSides::straight_and_left) {
            if (merge->first_branch_index == index) {
                *start_skew = one_sided;
            } else if (merge->first_connection_index == index) {
                *end_skew = one_sided;
            }
        } else if (merge->mirrored == SwitchTrackSides::left_and_right) {
            if (merge->first_branch_index == index) {
                *start_skew = two_sided;
            } else if (merge->first_connection_index == index) {
                *end_skew = two_sided;
            } else if (merge->second_branch_index == index) {
                *start_skew = -two_sided;
            } else if (merge->second_connection_index == index) {
                *end_skew = -two_sided;
            }
        }
    }
    auto const* const fork = shifting_switch_track<SwitchTrackForkSpecialTrack>();
    if (fork == nullptr) {
        return;
    }
    auto const& track_style = *fork->owner_coaster->style->track_style;
    auto const one_sided = track_style.special_tracks.switch_one_sided_angle;
    auto const two_sided = track_style.special_tracks.switch_two_sided_angle;
    auto const index = branch_index();
    if (fork->mirrored == SwitchTrackSides::straight_and_right) {
        if (fork->second_branch_index == index) {
            *end_skew = one_sided;
        } else if (fork->second_connection_index == index) {
            *start_skew = one_sided;
        }
    } else if (fork->mirrored == SwitchTrackSides::straight_and_left) {
        if (fork->first_branch_index == index) {
            *end_skew = -one_sided;
        } else if (fork->first_connection_index == index) {
            *start_skew = -one_sided;
        }
    } else if (fork->mirrored == SwitchTrackSides::left_and_right) {
        if (fork->first_branch_index == index) {
            *end_skew = -two_sided;
        } else if (fork->first_connection_index == index) {
            *start_skew = -two_sided;
        } else if (fork->second_branch_index == index) {
            *end_skew = two_sided;
        } else if (fork->second_connection_index == index) {
            *start_skew = two_sided;
        }
    }
}
}
