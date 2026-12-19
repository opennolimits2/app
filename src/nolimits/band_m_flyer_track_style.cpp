#include "nolimits/band_m_flyer_track_style.hpp"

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
void BandMFlyerTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module("base:data/coasterstyles/bandm/bmbrake_flyer");
    rotate_when_inverted(entry);
    apply_brake_consts(info, "bm_flyer", FIRST_BRAKE_TYPE_NAME);
}

void BandMFlyerTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module("base:data/coasterstyles/bandm/eddybrake_flyer");
    rotate_when_inverted(entry);
    apply_brake_consts(info, "bm_flyer", SECOND_BRAKE_TYPE_NAME);
}

void BandMFlyerTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const* request) const {
    auto& entry = info->lists.add_module("base:data/coasterstyles/bandm/BMfrictiontires_flyer");
    rotate_when_inverted(entry);
    auto const* const type_name = request->section_settings->type == SectionType::lift ? FIRST_LAUNCH_TRANSPORT_TYPE_NAME : SECOND_LAUNCH_TRANSPORT_TYPE_NAME;
    apply_transport_consts(info, "bm_flyer", type_name);
}

void BandMFlyerTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module("base:data/coasterstyles/bandm/eddybrake_flyer");
    rotate_when_inverted(entry);
    apply_transport_consts(info, "bm_flyer", SECOND_TRANSPORT_TYPE_NAME);
}

BandMFlyerTrackStyle::BandMFlyerTrackStyle() : BandMTrackStyle(TrackStyleId::band_m_flyer) {
}
}
