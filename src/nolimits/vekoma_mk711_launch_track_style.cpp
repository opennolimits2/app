#include "nolimits/vekoma_mk711_launch_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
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

#include <cstdint>
#include <optional>

namespace nolimits {
namespace {
constexpr std::int32_t MK711_FLANGE_COUNT = 12;

constexpr float MK711_FLANGE_RADIUS = 0.221f;

constexpr CrossTieFlag mk711_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;
}

void VekomaMK711LaunchTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                         TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                         double piece_end, double) const {
    build_tube_segment_meshes(
        job_state, table, segment, context, piece_length, piece_start, piece_end, 0.056f,
        [this] { return std::optional<CenterTube>(CenterTube{.radius = center_tube_radius, .third_scale = center_tube_height}); },
        mk711_cross_tie_flags, [this](Segment const* measured) { return static_cast<double>(spine_weight(measured)); });
}

engine::Vector2<float> const*VekomaMK711LaunchTrackStyle::rail_position(std::uint32_t index, std::int32_t slot) const {
    if (slot != 0) {
        return nullptr;
    }
    return rail_position_up_to(this, index, 2);
}

void VekomaMK711LaunchTrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t) const {
    stack->add_line(&rail_points[0], &rail_points[2]);
    stack->add_line(&rail_points[2], &rail_points[1]);
}

engine::Vector3<double> VekomaMK711LaunchTrackStyle::center_offset(Segment const*, std::int32_t) const {
    return constant_center_offset(-0.48);
}

void VekomaMK711LaunchTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module(engine::FilePath("base:data/coasterstyles/misc/corkscrew_brake"));
    entry.transform.translate_locally(0.0f, 0.19f, 0.0f);
    apply_brake_consts(info, "vek_mk711_launch", FIRST_BRAKE_TYPE_NAME);
}

void VekomaMK711LaunchTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "vek_mk711_launch", SECOND_BRAKE_TYPE_NAME);
}

void VekomaMK711LaunchTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module(engine::FilePath("base:data/coasterstyles/misc/corkscrew_wheel"));
    entry.transform.translate_locally(0.0f, 0.19f, 0.0f);
    apply_transport_consts(info, "vek_mk711_launch", FIRST_TRANSPORT_TYPE_NAME);
}

void VekomaMK711LaunchTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module(engine::FilePath("base:data/coasterstyles/misc/15miscLIM"));
    entry.transform.rows = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, -0.22f}, {0.0f, 0.0f, 1.0f, 0.0f}}};
    apply_transport_consts(info, "vek_mk711_launch", SECOND_TRANSPORT_TYPE_NAME);
}

void VekomaMK711LaunchTrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    auto const flange_parameters = BoltFlangeParameters{.start_angle = engine::radians(15.0f),
                                                        .bolt_size = 0.0f,
                                                        .diameter_override = 0.1f,
                                                        .reversed = false,
                                                        .adds_wedge_heads = false,
                                                        .places_bolts = true,
                                                        .skips_plate = true,
                                                        .sinks_into_tube = false,
                                                        .low_render_layer = false,
                                                        .overrides_diameter = false};
    ModelPlacementParameters tie_parameters;
    tie_parameters.places_bolts = true;
    if (context->at_piece_start) {
        {
            engine::FilePath const path("base:data/coasterstyles/vek_mk711/mk711_launch_tie_start_best.lwo");
            place_model(context, &path, &tie_parameters);
        }
        auto const flange_height = center_tube_height;
        auto const flange_inner_radius = center_tube_radius;
        auto* const material = context->output->tie_material();
        mutable_context->place_nut_flange(MK711_FLANGE_COUNT, material, &flange_parameters, 0.0f, flange_height, 0.0f, MK711_FLANGE_RADIUS,
                                          flange_inner_radius);
        return;
    }
    if (context->at_piece_end) {
        {
            engine::FilePath const path("base:data/coasterstyles/vek_mk711/mk711_launch_tie_end_best.lwo");
            place_model(context, &path, &tie_parameters);
        }
        auto const flange_height = center_tube_height;
        auto const flange_inner_radius = center_tube_radius;
        auto* const material = context->output->tie_material();
        mutable_context->place_bolt_flange(MK711_FLANGE_COUNT, material, &flange_parameters, 0.0f, flange_height, 0.0f, MK711_FLANGE_RADIUS,
                                           flange_inner_radius);
        return;
    }
    ModelPlacementParameters const parameters;
    if (context->level == TrackMeshLevel::highest) {
        engine::FilePath const path("base:data/coasterstyles/vek_mk711/mk711_launch_tie_best.lwo");
        place_model(context, &path, &parameters);
        return;
    }
    engine::FilePath const path("base:data/coasterstyles/vek_mk711/mk711_launch_tie_normal.lwo");
    place_model(context, &path, &parameters);
}

VekomaMK711LaunchTrackStyle::VekomaMK711LaunchTrackStyle() : TrackStyle(TrackStyleId::vekoma_mk711_launch, 0.7) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("trackstyles/vek_junior_trackstyle.xml"));
    chain.antiroll_skip_left_when_tire = true;
    chain.antiroll_skip_right_when_tire = true;
    rail_points[0] = {.x = 0.35f, .y = 0.0f};
    rail_points[1] = {.x = -0.35f, .y = 0.0f};
    rail_points[2] = {.x = 0.0f, .y = -0.45f};
    center_tube_height = -0.45f;
    center_tube_radius = 0.137f;
    core.reset_spine_types();
    spine_type = core.set_spine_type(0, "With Spine");
    spine_type->weight = 0.9f;
}
}
