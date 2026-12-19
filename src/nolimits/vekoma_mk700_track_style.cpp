#include "nolimits/vekoma_mk700_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
engine::Vector2<float> const*VekomaMK700TrackStyle::rail_position(std::uint32_t index, std::int32_t slot) const {
    return rail_position_up_to(this, index, slot == 1 ? 2 : 1);
}

void VekomaMK700TrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const {
    if (slot == 1) {
        stack->add_line(&rail_points[0], &rail_points[2]);
        stack->add_line(&rail_points[2], &rail_points[1]);
        return;
    }
    stack->add_line(&rail_points[0], &rail_points[1]);
}

engine::Vector3<double> VekomaMK700TrackStyle::center_offset(Segment const* segment, std::int32_t slot) const {
    auto const wide = mapped_slot(segment) == 1 || slot == 2;
    return constant_center_offset(wide ? -0.3 : -0.1);
}

void VekomaMK700TrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module(engine::FilePath("base:data/coasterstyles/misc/corkscrew_brake"));
    auto const offset = style_id == TrackStyleId::vekoma_mk711 ? 0.34f : 0.36f;
    entry.transform.translate_locally(0.0f, offset, 0.0f);
    apply_brake_consts(info, "vek_mk700", FIRST_BRAKE_TYPE_NAME);
}

void VekomaMK700TrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    {
        apply_brake_consts(info, "vek_mk700", SECOND_BRAKE_TYPE_NAME);
    }
    if (style_id != TrackStyleId::vekoma_mk711) {
        return;
    }
    apply_brake_consts(info, "vek_mk711", SECOND_BRAKE_TYPE_NAME);
}

void VekomaMK700TrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module(engine::FilePath("base:data/coasterstyles/misc/corkscrew_wheel"));
    auto const offset = style_id == TrackStyleId::vekoma_mk711 ? 0.32f : 0.34f;
    entry.transform.translate_locally(0.0f, offset, 0.0f);
    apply_transport_consts(info, "vek_mk700", FIRST_TRANSPORT_TYPE_NAME);
}

void VekomaMK700TrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module(engine::FilePath("base:data/coasterstyles/misc/15miscLIM"));
    auto const height = style_id == TrackStyleId::vekoma_mk711 ? -0.12f : -0.08f;
    entry.transform.rows = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, height}, {0.0f, 0.0f, 1.0f, 0.0f}}};
    apply_transport_consts(info, "vek_mk700", SECOND_TRANSPORT_TYPE_NAME);
}

VekomaMK700TrackStyle::VekomaMK700TrackStyle(TrackStyleId track_style_id) : TrackStyle(track_style_id, 0.7) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("trackstyles/vek_junior_trackstyle.xml"));
    chain.antiroll_skip_left_when_tire = true;
    chain.antiroll_skip_right_when_tire = true;
    center_tube_height = -0.28f;
    center_tube_radius = style_id == TrackStyleId::vekoma_mk711 ? 0.15f : 0.10795f;
    rail_points[0] = {.x = 0.35f, .y = 0.0f};
    rail_points[1] = {.x = -0.35f, .y = 0.0f};
    rail_points[2] = {.x = 0.0f, .y = -0.28f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(0, "No Spine");
    spine_type->kind = RailConnectorPlacementType::junior_rail_connector;
    spine_type->weight = 0.9f;
    spine_type = core.set_spine_type(1, "With Spine");
    spine_type->weight = 0.9f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::junior_rail_connector, 0.8, 0.16, 0.0);
}
}
