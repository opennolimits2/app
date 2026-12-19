#include "nolimits/intamin_impulse_track_style.hpp"

#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/intamin900_track_style.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

namespace nolimits {
void IntaminImpulseTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("impulse_brake_new");
    apply_brake_consts(info, "int_impulse", FIRST_BRAKE_TYPE_NAME);
}

void IntaminImpulseTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("impulse_lim");
    apply_brake_consts(info, "int_impulse", SECOND_BRAKE_TYPE_NAME);
}

void IntaminImpulseTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("impulse_lim");
    apply_transport_consts(info, "int_impulse", FIRST_TRANSPORT_TYPE_NAME);
}

void IntaminImpulseTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("impulse_lim");
    apply_transport_consts(info, "int_impulse", SECOND_TRANSPORT_TYPE_NAME);
}

IntaminImpulseTrackStyle::IntaminImpulseTrackStyle() : Intamin900TrackStyle(TrackStyleId::intamin_impulse) {
}
}
