#include "nolimits/gerstlauer_airtime_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
engine::Vector3<double> GerstlauerAirtimeTrackStyle::center_offset(Segment const* segment, std::int32_t) const {
    return {.x = 0, .y = mapped_slot(segment) == 0 ? -0.88 : -0.07, .z = 0};
}

void GerstlauerAirtimeTrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const {
    add_rail_lines(stack, slot, slot == 0);
}

std::int32_t GerstlauerAirtimeTrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    if (requested != 0) {
        return requested;
    }
    return segment->infinity_mapped_slot();
}

void GerstlauerAirtimeTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "gerst_ac", FIRST_BRAKE_TYPE_NAME);
}

void GerstlauerAirtimeTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "gerst_ac", FIRST_TRANSPORT_TYPE_NAME);
}

void GerstlauerAirtimeTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "gerst_ac", SECOND_TRANSPORT_TYPE_NAME);
}

GerstlauerAirtimeTrackStyle::GerstlauerAirtimeTrackStyle() : TrackStyle(TrackStyleId::gerstlauer_airtime, 0.92) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("base:data/coasterstyles/gerst_ac/gerst_ac_trackstyle.xml"));
    chain.antiroll_skip_left_when_tire = true;
    chain.antiroll_skip_right_when_tire = true;
    rail_points[0] = {.x = -0.46f, .y = 0.0f};
    rail_points[1] = {.x = 0.46f, .y = 0.0f};
    rail_points[2] = {.x = 0.0f, .y = -0.8f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(0, "3 Pipe");
    spine_type->kind = RailConnectorPlacementType::gerstlauer_ac_three_tube;
    spine_type->weight = 1.0f;
    spine_type = core.set_spine_type(1, "2 Pipe with Cross Ties");
    spine_type->kind = RailConnectorPlacementType::gerstlauer_ac_two_tube;
    spine_type->weight = 1.0f;
    spine_type = core.set_spine_type(2, "2 Pipe with Diagonals");
    spine_type->kind = RailConnectorPlacementType::gerstlauer_ac_two_tube;
    spine_type->weight = 1.0f;
    spine_type = core.set_spine_type(3, "2 Pipe with Diagonals and Cross Ties");
    spine_type->kind = RailConnectorPlacementType::gerstlauer_ac_two_tube;
    spine_type->weight = 1.0f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::gerstlauer_ac_two_tube, 2.0, 0.1, 0.0);
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::gerstlauer_ac_three_tube, 2.0, 0.28, 0.0);
}
}
