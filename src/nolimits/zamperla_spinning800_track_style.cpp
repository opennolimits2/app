#include "nolimits/zamperla_spinning800_track_style.hpp"

#include "engine/base_object.hpp"
#include "engine/file_path.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr CrossTieFlag spinning_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::level_zero_color_map;
}

engine::Vector2<float> const*ZamperlaSpinning800TrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_up_to(this, index, 1);
}

engine::Vector3<double> ZamperlaSpinning800TrackStyle::center_offset(Segment const*, std::int32_t) const {
    return constant_center_offset(-0x1.99999ap-5);
}

void ZamperlaSpinning800TrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("zamtwist_brake"));
    apply_brake_consts(info, "zamp_spinner", FIRST_BRAKE_TYPE_NAME);
}

void ZamperlaSpinning800TrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("zamtwist_lim"));
    apply_brake_consts(info, "zamp_spinner", SECOND_BRAKE_TYPE_NAME);
}

void ZamperlaSpinning800TrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("zamtwist_tires"));
    apply_transport_consts(info, "zamp_spinner", FIRST_TRANSPORT_TYPE_NAME);
}

void ZamperlaSpinning800TrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("zamtwist_lim"));
    apply_transport_consts(info, "zamp_spinner", SECOND_TRANSPORT_TYPE_NAME);
}

void ZamperlaSpinning800TrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                           TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                           double piece_end, double) const {
    build_tube_segment_meshes(job_state, table, segment, context, piece_length, piece_start, piece_end, 0.061f,
                                   no_center_tube, spinning_cross_tie_flags, [](Segment const* measured) { return measured->tie_spacing_factor() * 0.5; });
}

void ZamperlaSpinning800TrackStyle::build_tie_step(TrackMeshContext const* context) const {
    if (context->at_piece_start) {
        ModelPlacementParameters parameters;
        parameters.places_bolts = !context->open_start;
        engine::FilePath const path("zamtwist_tie_start.lwo");
        place_model(context, &path, &parameters);
        return;
    }
    if (context->at_piece_end) {
        ModelPlacementParameters parameters;
        parameters.places_bolts = !context->open_end;
        engine::FilePath const path("zamtwist_tie_end.lwo");
        place_model(context, &path, &parameters);
        return;
    }
    ModelPlacementParameters const parameters;
    engine::FilePath const path("zamtwist_tie.lwo");
    place_model(context, &path, &parameters);
}

ZamperlaSpinning800TrackStyle::ZamperlaSpinning800TrackStyle() : TrackStyle(TrackStyleId::zamperla_spinning_800, 0.8) {
    load_style_file(engine::FilePath("trackstyles/zamperla_spinning800_trackstyle.xml"));
    rail_points[0] = {.x = 0.4f, .y = 0.0f};
    rail_points[1] = {.x = -0.4f, .y = 0.0f};
    core.reset_spine_types();
    auto* const spine_type = core.set_spine_type(0, "Standard");
    spine_type->kind = RailConnectorPlacementType::zamperla_spinning_rasc;
    spine_type->weight = 0.5f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::zamperla_spinning_rasc, 1.0, 0.3, 0.0);
}
}
