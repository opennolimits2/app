#include "nolimits/band_m_wing_track_style.hpp"

#include "nolimits/band_m_track_style.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

namespace nolimits {
void BandMWingTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("base:data/coasterstyles/bandm_wing_track/bmbrake_wing");
    apply_brake_consts(info, "bm_wing", FIRST_BRAKE_TYPE_NAME);
}

void BandMWingTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("base:data/coasterstyles/bandm_wing_track/eddybrake_wing");
    apply_brake_consts(info, "bm_wing", SECOND_BRAKE_TYPE_NAME);
}

void BandMWingTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const* request) const {
    info->lists.add_module("base:data/coasterstyles/bandm_wing_track/BMfrictiontires_wing");
    auto const type = request->section_settings->type;
    auto const* const second_or_third = type == SectionType::station ? SECOND_LAUNCH_TRANSPORT_TYPE_NAME : "transporta3";
    apply_transport_consts(info, "bm_wing", type == SectionType::lift ? FIRST_LAUNCH_TRANSPORT_TYPE_NAME : second_or_third);
}

void BandMWingTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("base:data/coasterstyles/bandm_wing_track/LIM_wing");
    apply_transport_consts(info, "bm_wing", SECOND_TRANSPORT_TYPE_NAME);
}

BandMWingTrackStyle::BandMWingTrackStyle() : BandMTrackStyle(TrackStyleId::band_m_wing) {
}
}
