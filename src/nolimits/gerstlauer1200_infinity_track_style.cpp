#include "nolimits/gerstlauer1200_infinity_track_style.hpp"

#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/gerstlauer1200_track_style.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
std::int32_t Gerstlauer1200InfinityTrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    std::int32_t slot = static_cast<std::uint32_t>(requested) < 7 ? requested : 0;
    if (segment->track()->is_switch_or_transfer()) {
        if (slot == 2) {
            slot = 0;
        } else if (slot == 6) {
            slot = 4;
        } else if (slot == 5) {
            slot = 3;
        }
    }
    auto const* const section = segment->section;
    if (section->has_friction_brakes() || section->has_magnetic_brakes()) {
        slot = static_cast<std::uint32_t>(slot - 3) < 4 ? 3 : 0;
    }
    auto const folded = static_cast<std::uint32_t>(slot - 3) < 4 ? 3 : 0;
    return section->has_friction_tires() ? folded : slot;
}

void Gerstlauer1200InfinityTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("base:data/coasterstyles/gerst_infinity/gerst_IC_frictionbrake");
    apply_brake_consts(info, "gerst_1200inf", FIRST_BRAKE_TYPE_NAME);
}

void Gerstlauer1200InfinityTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("base:data/coasterstyles/gerst_infinity/gerst_IC_magbrake_dynamic");
    apply_brake_consts(info, "gerst_1200inf", SECOND_BRAKE_TYPE_NAME);
}

void Gerstlauer1200InfinityTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "gerst_1200inf", SECOND_TRANSPORT_TYPE_NAME);
}

Gerstlauer1200InfinityTrackStyle::Gerstlauer1200InfinityTrackStyle() : Gerstlauer1200TrackStyle(TrackStyleId::gerstlauer_1200_infinity) {
}
}
