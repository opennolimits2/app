#include "nolimits/band_m_dive_track_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/band_m_track_style.hpp"
#include "nolimits/box_spine_settings.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
BandMTrackStyle::SpineCenterOffset BandMDiveTrackStyle::spine_center_offset(std::int32_t slot) const {
    switch (slot) {
    case MEDIUM_BOX_SLOT:
        return {.offset = -1.141};
    case LARGE_BOX_SLOT:
        return {.offset = -1.31};
    case DEFAULT_SLOT:
        return {.offset = -1.102, .fixed = true};
    default:
        return {.offset = -0.972};
    }
}

void BandMDiveTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                 TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                 double piece_end, double) const {
    auto const weight = spine_weight(segment);
    BoxSpineSettings settings = {};
    auto const on_lift = context->chain_lift || context->anti_rollback;
    auto const segment_spacing = on_lift ? weight * 0.5f : weight;
    auto const track_width = static_cast<float>(core.track_width);
    settings.mirrored = true;
    add_segment_meshes(job_state, table, segment, context, &settings, piece_length, piece_start, piece_end, 0.0, 0.0762f, track_width,
                       segment_spacing, on_lift);
}

std::int32_t BandMDiveTrackStyle::has_feature(std::int32_t kind, Segment const* segment) const {
    if (kind == 4 || kind == 5) {
        return 1;
    }
    if (kind == 6) {
        return tube_spine(segment) ? 1 : 0;
    }
    return 0;
}

void BandMDiveTrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t) const {
    auto const* const first_rail = &rail_points[0];
    auto const* const second_rail = &rail_points[1];
    auto const* const third_rail = &rail_points[2];
    engine::Vector2<float> const lowered = {.x = third_rail->x + (-0.2f), .y = third_rail->y + 0.0f};
    engine::Vector2<float> const raised = {.x = third_rail->x + 0.2f, .y = lowered.y};
    stack->add_line(first_rail, &lowered);
    stack->add_line(&lowered, third_rail);
    stack->add_line(third_rail, &raised);
    stack->add_line(&raised, second_rail);
}

void BandMDiveTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module("base:data/coasterstyles/divecoaster/bmdive_brake");
    entry.transform.translate_locally(0.0f, 0.0f, 0.05f);
    apply_brake_consts(info, "bm_dive", FIRST_BRAKE_TYPE_NAME);
}

void BandMDiveTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("base:data/coasterstyles/divecoaster/bmdive_lim");
    apply_brake_consts(info, "bm_dive", SECOND_BRAKE_TYPE_NAME);
}

void BandMDiveTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module("base:data/coasterstyles/divecoaster/bmdive_frictiontires");
    entry.transform.translate_locally(0.0f, 0.0f, -0.21f);
    apply_transport_consts(info, "bm_dive", "transporta");
}

void BandMDiveTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("base:data/coasterstyles/divecoaster/bmdive_lim");
    apply_transport_consts(info, "bm_dive", SECOND_TRANSPORT_TYPE_NAME);
}

BandMDiveTrackStyle::BandMDiveTrackStyle() : BandMTrackStyle(TrackStyleId::band_m_sitdown) {
    load_style_file(engine::FilePath("divecoaster/trackstyle.xml"));
    style_id = TrackStyleId::band_m_dive;
    core.track_width = 0x1.d42c3c4p0;
    rail_points[0] = {.x = -0.9144f, .y = 0.0f};
    rail_points[1] = {.x = 0.9144f, .y = 0.0f};
    rail_points[2] = {.x = 0.0f, .y = -0.35f};
    core.reset_spine_types();
    core.set_spine_type(0, "Standard Box")->weight = 1.35f;
    core.set_spine_type(1, "Medium Box")->weight = 1.35f;
    core.set_spine_type(2, "Large Box")->weight = 1.35f;
    core.set_spine_type(3, "Lowered Box")->weight = 1.35f;
}
}
