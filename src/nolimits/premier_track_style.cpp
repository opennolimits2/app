#include "nolimits/premier_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <array>
#include <cstdint>
#include <optional>

namespace nolimits {
namespace {
constexpr float CENTER_TUBE_HEIGHT = -0.255f;

constexpr float BOLT_REACH = 0.33f;

constexpr float BOLT_ROW_OFFSET = 0.035f;

constexpr float BOLT_HEIGHT = 0.03f;

constexpr float BOLT_SPREAD = 0.023f;

constexpr std::int32_t FLANGE_COUNT = 0x10;

constexpr float FLANGE_RADIUS = 0.18f;

constexpr float FLANGE_INNER_RADIUS = 0.14224f;

constexpr float TIE_VERTICAL_OFFSET = 0.001f;

constexpr CrossTieFlag premier_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::level_two | CrossTieFlag::odd_step_count | CrossTieFlag::allows_two_steps | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map | CrossTieFlag::level_one_texture;
}

void PremierTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                               TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                               double piece_end, double) const {
    build_tube_segment_meshes(
        job_state, table, segment, context, piece_length, piece_start, piece_end, 0.06604f,
        [] { return std::optional<CenterTube>(CenterTube{.radius = 0.14224f, .third_scale = CENTER_TUBE_HEIGHT}); },
        premier_cross_tie_flags, [this](Segment const* measured) { return static_cast<double>(spine_weight(measured) * 0.5f); });
}

engine::Vector2<float> const*PremierTrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_up_to(this, index, 2);
}

engine::Vector3<double> PremierTrackStyle::center_offset(Segment const*, std::int32_t) const {
    return constant_center_offset(static_cast<double>(-0.39724f));
}

void PremierTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("limlaunched_brake"));
    apply_brake_consts(info, "premier", FIRST_BRAKE_TYPE_NAME);
}

void PremierTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("limlaunched_wheel"));
    apply_brake_consts(info, "premier", SECOND_BRAKE_TYPE_NAME);
}

void PremierTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("limlaunched_wheel"));
    apply_transport_consts(info, "premier", FIRST_TRANSPORT_TYPE_NAME);
}

void PremierTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("limlaunched_lim"));
    apply_transport_consts(info, "premier", SECOND_TRANSPORT_TYPE_NAME);
}

void PremierTrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    auto const flange_height = CENTER_TUBE_HEIGHT;
    auto const flange_parameters = BoltFlangeParameters{.start_angle = engine::radians(90.0f),
                                                        .bolt_size = 0.0f,
                                                        .diameter_override = 0.1f,
                                                        .reversed = false,
                                                        .adds_wedge_heads = false,
                                                        .places_bolts = true,
                                                        .skips_plate = false,
                                                        .sinks_into_tube = false,
                                                        .low_render_layer = false,
                                                        .overrides_diameter = false};
    auto const place_bolts = [&](bool rotated) {
        auto const place_bolt = [&](float x, float y) {
            if (rotated) {
                mutable_context->place_rotated_half_turn(1, x, y, BOLT_HEIGHT, BOLT_SPREAD);
                return;
            }
            mutable_context->place(0, x, y, BOLT_HEIGHT, BOLT_SPREAD);
        };
        place_bolt(BOLT_REACH, BOLT_ROW_OFFSET);
        place_bolt(BOLT_REACH, -BOLT_ROW_OFFSET);
        place_bolt(-BOLT_REACH, BOLT_ROW_OFFSET);
        place_bolt(-BOLT_REACH, -BOLT_ROW_OFFSET);
    };
    if (context->at_piece_start) {
        if (context->open_start) {
            return;
        }
        place_bolts(true);
        auto* const material = context->output->main_material();
        mutable_context->place_nut_flange(FLANGE_COUNT, material, &flange_parameters, 0.0f, flange_height, 0.0f, FLANGE_RADIUS,
                                          FLANGE_INNER_RADIUS);
        ModelPlacementParameters parameters;
        parameters.vertical_offset = -TIE_VERTICAL_OFFSET;
        engine::FilePath const path("tie_start.lwo");
        place_model(context, &path, &parameters);
        return;
    }
    if (context->at_piece_end) {
        if (context->open_end) {
            return;
        }
        place_bolts(false);
        auto* const material = context->output->main_material();
        mutable_context->place_bolt_flange(FLANGE_COUNT, material, &flange_parameters, 0.0f, flange_height, 0.0f, FLANGE_RADIUS,
                                           FLANGE_INNER_RADIUS);
        ModelPlacementParameters parameters;
        parameters.vertical_offset = TIE_VERTICAL_OFFSET;
        engine::FilePath const path("tie_end.lwo");
        place_model(context, &path, &parameters);
        return;
    }
    if ((context->step_index & 1) == 0) {
        return;
    }
    ModelPlacementParameters const parameters;
    if (context->level == TrackMeshLevel::high) {
        engine::FilePath const path("tie_good.lwo");
        place_model(context, &path, &parameters);
        return;
    }
    if (context->level != TrackMeshLevel::highest) {
        engine::FilePath const path("tie_norm.lwo");
        place_model(context, &path, &parameters);
        return;
    }
    engine::FilePath const path("tie_best.lwo");
    place_model(context, &path, &parameters);
}

PremierTrackStyle::PremierTrackStyle() : TrackStyle(TrackStyleId::premier, 0.9144) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("premier_limlaunched/trackstyle.xml"));
    rail_points[0] = {.x = static_cast<float>(core.track_width * 0.5), .y = 0.0f};
    rail_points[1] = {.x = 0.0f, .y = CENTER_TUBE_HEIGHT};
    rail_points[2] = {.x = static_cast<float>(core.track_width * -0.5), .y = 0.0f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(0, "Standard");
    spine_type->weight = 1.2f;
}
}
