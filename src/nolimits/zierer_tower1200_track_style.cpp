#include "nolimits/zierer_tower1200_track_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/section.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
void ZiererTower1200TrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const {
    add_rail_lines(stack, slot, slot == 2);
}

void ZiererTower1200TrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "zierer_tower", FIRST_BRAKE_TYPE_NAME);
}

void ZiererTower1200TrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "zierer_tower", SECOND_BRAKE_TYPE_NAME);
}

void ZiererTower1200TrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "zierer_tower", FIRST_TRANSPORT_TYPE_NAME);
}

void ZiererTower1200TrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const* request) const {
    auto const type_name =
        request->section_settings->type != SectionType::track ? "transportb1" : "transportb2";
    apply_transport_consts(info, "zierer_tower", type_name);
}

ZiererTower1200TrackStyle::ZiererTower1200TrackStyle() : TrackStyle(TrackStyleId::zierer_tower_1200, 1.2) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("trackstyles/zierer_1200_trackstyle.xml"));
    rail_points[0] = {.x = 0.6f, .y = 0.0f};
    rail_points[1] = {.x = -0.6f, .y = 0.0f};
    rail_points[2] = {.x = 0.0f, .y = -1.04f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(1, "2 Pipe");
    spine_type->kind = RailConnectorPlacementType::zierer_tc1200_two_tube;
    spine_type->scale = 0.32384999999999997;
    spine_type->weight = 0.9f;
    spine_type = core.set_spine_type(0, "2 Pipe with diagonal ties");
    spine_type->kind = RailConnectorPlacementType::zierer_tc1200_two_tube;
    spine_type->scale = 0.32384999999999997;
    spine_type->weight = 0.9f;
    spine_type = core.set_spine_type(2, "3 Pipe");
    spine_type->kind = RailConnectorPlacementType::zierer_tc1200_three_tube_connector;
    spine_type->weight = 0.9f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::zierer_tc1200_two_tube, 1.8, 0.4, 0.0);
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::zierer_tc1200_three_tube_connector, 1.8, 0.4, 0.0);
}
}
