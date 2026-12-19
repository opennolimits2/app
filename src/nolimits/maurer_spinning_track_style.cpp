#include "nolimits/maurer_spinning_track_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
namespace {
using Point = engine::Vector3<float>;

constexpr BoxBeamOption spinning_beam_options_level_zero = BoxBeamOption::noisy_texture | BoxBeamOption::octagonal;

constexpr BoxBeamOption spinning_beam_options_level_one = BoxBeamOption::noisy_texture | BoxBeamOption::chamfered;

constexpr BoxBeamOption spinning_beam_options_other_levels = BoxBeamOption::noisy_texture;

constexpr float SPINNING_BEAM_REACH = 0.34f;

constexpr float SPINNING_BEAM_DEPTH = -0.015f;

constexpr float SPINNING_BEAM_END_HEIGHT = 0.035f;

constexpr float SPINNING_BEAM_SIZE = 0.05f;

constexpr CrossTieFlag spinning_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::allows_two_steps | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;
}

engine::Vector2<float> const*MaurerSpinningTrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_up_to(this, index, 1);
}

engine::Vector3<double> MaurerSpinningTrackStyle::center_offset(Segment const*, std::int32_t) const {
    return constant_center_offset(-0.09);
}

void MaurerSpinningTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("mspinnerbrake"));
    apply_brake_consts(info, "maurer_spinning", FIRST_BRAKE_TYPE_NAME);
}

void MaurerSpinningTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("mspinnerlim"));
    apply_brake_consts(info, "maurer_spinning", SECOND_BRAKE_TYPE_NAME);
}

void MaurerSpinningTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "maurer_spinning", FIRST_TRANSPORT_TYPE_NAME);
}

void MaurerSpinningTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("mspinnerlim"));
    apply_transport_consts(info, "maurer_spinning", SECOND_TRANSPORT_TYPE_NAME);
}

void MaurerSpinningTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                      TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                      double piece_end, double) const {
    build_tube_segment_meshes(job_state, table, segment, context, piece_length, piece_start, piece_end, 0.05f,
                                   no_center_tube, spinning_cross_tie_flags,
                                   [this](Segment const* measured) { return static_cast<double>(spine_weight(measured)); });
}

void MaurerSpinningTrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto const level = context->level;
    auto options = spinning_beam_options_other_levels;
    if (level == TrackMeshLevel::high) {
        options = spinning_beam_options_level_one;
    }
    if (level == TrackMeshLevel::highest) {
        options = spinning_beam_options_level_zero;
    }
    auto const place_beam = [&](float height, float width) {
        auto* const material = context->output->tie_material();
        Point const from = {.x = -SPINNING_BEAM_REACH, .y = SPINNING_BEAM_DEPTH, .z = height};
        Point const to = {.x = SPINNING_BEAM_REACH, .y = SPINNING_BEAM_DEPTH, .z = height};
        auto const beam_options = options;
        context->add_context_box_beam(material, &beam_options, &from, &to, width, SPINNING_BEAM_SIZE, 0.0f);
    };
    auto const place_tie = [&](ModelPlacementParameters const& parameters) {
        if (level == TrackMeshLevel::highest) {
            engine::FilePath const path("mspintie_start_best.lwo");
            place_model(context, &path, &parameters);
            return;
        }
        engine::FilePath const path("mspintie_start_good.lwo");
        place_model(context, &path, &parameters);
    };
    if (context->at_piece_start) {
        ModelPlacementParameters parameters;
        parameters.places_bolts = !context->open_start;
        place_tie(parameters);
        place_beam(-SPINNING_BEAM_END_HEIGHT, SPINNING_BEAM_SIZE);
        return;
    }
    if (context->at_piece_end) {
        ModelPlacementParameters parameters;
        parameters.places_bolts = !context->open_end;
        parameters.first_bolt_option = true;
        parameters.rotated_half_turn = true;
        place_tie(parameters);
        place_beam(SPINNING_BEAM_END_HEIGHT, SPINNING_BEAM_SIZE);
        return;
    }
    place_beam(0.0f, 0.08f);
}

MaurerSpinningTrackStyle::MaurerSpinningTrackStyle() : TrackStyle(TrackStyleId::maurer_spinning, 0.68) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("maurer_spinner/trackstyle.xml"));
    rail_points[0] = {.x = 0.35f, .y = 0.0f};
    rail_points[1] = {.x = -0.35f, .y = 0.0f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(0, "Standard");
    spine_type->kind = RailConnectorPlacementType::maurer_spinning_rasc;
    spine_type->weight = 0.4f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::maurer_spinning_rasc, 0.8, 0.3, 0.0);
}
}
