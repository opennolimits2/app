#include "nolimits/base_track.hpp"

#include "engine/allege.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/nl4d_parameter_point.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_point.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

namespace {

TrackPoint* checked_track_point(std::vector<engine::IntrusivePointer<TrackPoint>> const& track_points, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, track_points.size());
    return track_points[index].get();
}

}

template <typename Cast>
std::int32_t CustomTrack::checked_count(std::vector<engine::IntrusivePointer<TrackPoint>> const& track_points, Cast cast) {
    auto const count = static_cast<std::int32_t>(track_points.size());
    std::int32_t found = 0;
    if (count < 1) {
        return found;
    }
    auto const limit = static_cast<std::size_t>(static_cast<std::uint32_t>(count));
    for (std::size_t index = 0; index != limit; ++index) {
        if (cast(checked_track_point(track_points, index)) != nullptr) {
            ++found;
        }
    }
    return found;
}

template <typename Cast>
auto BaseTrack::nth_cast(std::vector<engine::IntrusivePointer<TrackPoint>> const& track_points, std::int32_t wanted, Cast cast) {
    std::int32_t found = 0;
    for (auto const& track_point : track_points) {
        auto* cast_point = cast(track_point.get());
        if (cast_point == nullptr) {
            continue;
        }
        if (found == wanted) {
            return cast_point;
        }
        ++found;
    }
    ASSERT(false);
}

template <typename Cast, typename Point>
std::int32_t BaseTrack::cast_index(std::vector<engine::IntrusivePointer<TrackPoint>> const& track_points, Point const* point, Cast cast) {
    std::int32_t found = 0;
    for (auto const& track_point : track_points) {
        auto* cast_point = cast(track_point.get());
        if (cast_point == nullptr) {
            continue;
        }
        if (cast_point == point) {
            return found;
        }
        ++found;
    }
    return -1;
}

namespace {

constexpr auto TRACK_TRIGGER_CAST = [](TrackPoint* track_point) { return track_point->as_track_trigger_point(); };
constexpr auto FOUR_DIMENSIONAL_CAST = [](TrackPoint* track_point) { return track_point->as_four_dimensional_parameter_point(); };

}

void const* track_point_interface_identifier() {
    static std::byte identifier{};
    return &identifier;
}

TrackTriggerPoint* BaseTrack::track_trigger_point(std::int32_t index) const {
    return nth_cast(track_points, index, TRACK_TRIGGER_CAST);
}

std::int32_t BaseTrack::track_trigger_point_index(TrackTriggerPoint const* point) const {
    return cast_index(track_points, point, TRACK_TRIGGER_CAST);
}

NL4DParameterPoint* BaseTrack::four_dimensional_parameter_point(std::int32_t index) const {
    return nth_cast(track_points, index, FOUR_DIMENSIONAL_CAST);
}

std::int32_t BaseTrack::four_dimensional_parameter_point_index(NL4DParameterPoint const* point) const {
    return cast_index(track_points, point, FOUR_DIMENSIONAL_CAST);
}

std::int32_t CustomTrack::roll_point_count(bool include_start, bool include_end) const {
    return include_start + checked_count(track_points, [](TrackPoint* track_point) { return track_point->as_roll_point(); }) + include_end;
}

RollPoint* CustomTrack::roll_point(std::int32_t index, bool include_start, bool include_end) const {
    auto wanted = index;
    if (include_start) {
        if (wanted == 0) {
            return start_roll_point.get();
        }
        --wanted;
    }
    auto const count = static_cast<std::int32_t>(track_points.size());
    std::int32_t found = 0;
    if (count >= 1) {
        auto const limit = static_cast<std::size_t>(static_cast<std::uint32_t>(count));
        for (std::size_t point_index = 0; point_index != limit; ++point_index) {
            auto* roll = checked_track_point(track_points, point_index)->as_roll_point();
            if (roll == nullptr) {
                continue;
            }
            if (found == wanted) {
                return roll;
            }
            ++found;
        }
    }
    if (include_end && found == wanted) {
        return end_roll_point.get();
    }
    ASSERT(false);
}

std::int32_t CustomTrack::support_track_point_count() const {
    return checked_count(track_points, [](TrackPoint* track_point) { return track_point->as_support_track_point(); });
}

SupportTrackPoint* CustomTrack::support_track_point(std::int32_t index) const {
    ASSERT(index >= 0);
    auto const count = static_cast<std::int32_t>(track_points.size());
    if (count >= 1) {
        std::int32_t found = 0;
        auto const limit = static_cast<std::size_t>(static_cast<std::uint32_t>(count));
        for (std::size_t point_index = 0; point_index != limit; ++point_index) {
            auto* support = checked_track_point(track_points, point_index)->as_support_track_point();
            if (support == nullptr) {
                continue;
            }
            if (found == index) {
                return support;
            }
            ++found;
        }
    }
    ASSERT(false);
}

}
