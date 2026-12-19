#include "nolimits/gerstlauer800_family_track_style.hpp"

#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/gerstlauer800_track_style.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

namespace nolimits {
void Gerstlauer800FamilyTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("base:data/coasterstyles/gerst_family/gerst_FC_brake");
    apply_brake_consts(info, "gerst_800fam", FIRST_BRAKE_TYPE_NAME);
}

void Gerstlauer800FamilyTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("base:data/coasterstyles/gerst_family/gerst_FC_LIM");
    apply_brake_consts(info, "gerst_800fam", SECOND_BRAKE_TYPE_NAME);
}

void Gerstlauer800FamilyTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("base:data/coasterstyles/gerst_family/gerst_FC_LIM");
    apply_transport_consts(info, "gerst_800fam", SECOND_TRANSPORT_TYPE_NAME);
}

Gerstlauer800FamilyTrackStyle::Gerstlauer800FamilyTrackStyle() : Gerstlauer800TrackStyle(TrackStyleId::gerstlauer_800_family) {
}
}
