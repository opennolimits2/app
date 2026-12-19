#include "nolimits/gerstlauer1200_ef3_track_style.hpp"

#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/gerstlauer1200_track_style.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
std::int32_t Gerstlauer1200EF3TrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    std::int32_t const clamped = static_cast<std::uint32_t>(requested) < 7 ? requested : 0;
    std::int32_t slot = static_cast<std::uint32_t>(clamped) < 3 ? clamped + 3 : requested;
    if (segment->track()->is_switch_or_transfer()) {
        if (slot == 6) {
            slot = 4;
        } else if (slot == 5) {
            slot = 3;
        }
    }
    auto const* const section = segment->section;
    if (section->has_friction_brakes() || section->has_magnetic_brakes()) {
        slot = 3;
    }
    return section->has_friction_tires() ? 3 : slot;
}

void Gerstlauer1200EF3TrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "gerst_1200ef3", FIRST_BRAKE_TYPE_NAME);
}

void Gerstlauer1200EF3TrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "gerst_1200ef3", SECOND_BRAKE_TYPE_NAME);
}

void Gerstlauer1200EF3TrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "gerst_1200ef3", FIRST_TRANSPORT_TYPE_NAME);
}

void Gerstlauer1200EF3TrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "gerst_1200ef3", SECOND_TRANSPORT_TYPE_NAME);
}

Gerstlauer1200EF3TrackStyle::Gerstlauer1200EF3TrackStyle() : Gerstlauer1200TrackStyle(TrackStyleId::gerstlauer_1200_ef3) {
}
}
