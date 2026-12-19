#include "nolimits/vekoma_flyer_track_style.hpp"

#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/corkscrew_track_style.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

namespace nolimits {
VekomaFlyerTrackStyle::VekomaFlyerTrackStyle() : CorkscrewTrackStyle(TrackStyleId::vekoma_flyer, 0) {
}

void VekomaFlyerTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "vek_flyer", FIRST_BRAKE_TYPE_NAME);
}

void VekomaFlyerTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "vek_flyer", SECOND_BRAKE_TYPE_NAME);
}

void VekomaFlyerTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "vek_flyer", FIRST_TRANSPORT_TYPE_NAME);
}

void VekomaFlyerTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "vek_flyer", SECOND_TRANSPORT_TYPE_NAME);
}
}
