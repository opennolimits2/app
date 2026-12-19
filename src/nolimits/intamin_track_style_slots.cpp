#include "nolimits/intamin_hyper_track_style.hpp"

#include "nolimits/intamin_impulse_track_style.hpp"
#include "nolimits/intamin_rocket_track_style.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track.hpp"

#include <cstdint>

namespace nolimits {

namespace {

constexpr std::int32_t SWITCH_TRACK_SLOT = 3;

std::int32_t normalized_requested_slot(std::int32_t requested) {
    return static_cast<std::uint32_t>(requested) > 5 ? 0 : requested;
}

}

std::int32_t IntaminHyperTrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    auto const* const track = segment->track();
    auto slot = normalized_requested_slot(requested);
    slot = (static_cast<std::uint32_t>(slot) & 0xfffffffe) == 4 ? 0 : slot;
    if (track->is_switch_track()) {
        return SWITCH_TRACK_SLOT;
    }
    if (segment->section->has_friction_brakes()) {
        return 2;
    }
    auto const alternative = (static_cast<std::uint32_t>(slot) & 0xfffffffe) == 4 ? 0 : slot;
    return style_id == TrackStyleId::intamin_rocket ? slot : alternative;
}

std::int32_t IntaminRocketTrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    auto const* const track = segment->track();
    auto const slot = normalized_requested_slot(requested);
    if (track->is_switch_track()) {
        return SWITCH_TRACK_SLOT;
    }
    auto const* const section = segment->section;
    if (section->has_friction_brakes()) {
        if (slot != 5) {
            return 1;
        }
        return section->has_friction_tires() ? 1 : 5;
    }
    auto const tires = section->has_friction_tires();
    auto const four_or_five = (static_cast<std::uint32_t>(slot) & 0xfffffffe) == 4;
    return four_or_five && tires ? 2 : slot;
}

std::int32_t IntaminImpulseTrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    auto const* const track = segment->track();
    auto slot = normalized_requested_slot(requested);
    slot = (static_cast<std::uint32_t>(slot) & 0xfffffffe) == 4 ? 0 : slot;
    if (track->is_switch_track()) {
        return SWITCH_TRACK_SLOT;
    }
    return segment->section->has_friction_brakes() ? 1 : slot;
}

}
