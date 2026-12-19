#include "nolimits/maurer_x_car_evolution1000_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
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
constexpr float EVOLUTION_TUBE_RADIUS = 0.08f;

constexpr float EVOLUTION_TUBE_OFFSET = 0.5f;

constexpr CrossTieFlag evolution_cross_tie_flags = CrossTieFlag::odd_step_count | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;
}

void MaurerXCarEvolution1000TrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                               TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                               double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto const current_slot = context->current_slot;
    auto const previous_flags = current_slot == context->previous_slot ? TubeFlag::spine : TubeFlag::spine | TubeFlag::start_cap;
    auto center_flags = current_slot == context->next_slot ? previous_flags : previous_flags | TubeFlag::end_cap;
    auto rail_flags = TubeFlag::rail;
    lod_set.set().add_tube_lods(job_state, table, track, context, &rail_flags, piece_length, piece_start, piece_end, EVOLUTION_TUBE_RADIUS,
                                -EVOLUTION_TUBE_OFFSET, 0.0f, 0.0, 0.0);
    auto mirrored_rail_flags = TubeFlag::mirrored_rail;
    lod_set.set().add_tube_lods(job_state, table, track, context, &mirrored_rail_flags, piece_length, piece_start, piece_end, EVOLUTION_TUBE_RADIUS,
                                EVOLUTION_TUBE_OFFSET, 0.0f, 0.0, 0.0);
    lod_set.set().add_tube_lods(job_state, table, track, context, &center_flags, piece_length, piece_start, piece_end, 0.115f,
                                0.0f, -0.87f, 0.0, 0.0);
    auto const weight = spine_weight(segment);
    auto cross_tie_flags = evolution_cross_tie_flags;
    auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
    segment_object->add_cross_ties(job_state, table, track,
                                   const_cast<Segment*>(segment), context, &cross_tie_flags, nullptr, piece_length, piece_start, piece_end,
                                   static_cast<double>(weight * 0.5f), 0.0);
    track->attach_lod_set(job_state, table, &lod_set.set());
}

engine::Vector2<float> const*MaurerXCarEvolution1000TrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_up_to(this, index, 2);
}

void MaurerXCarEvolution1000TrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const {
    add_rail_lines(stack, slot, true);
}

engine::Vector3<double> MaurerXCarEvolution1000TrackStyle::center_offset(Segment const*, std::int32_t) const {
    return constant_center_offset(-0x1.bd70a4p-1);
}

std::int32_t MaurerXCarEvolution1000TrackStyle::plain_track_slot(Segment const*, std::int32_t) const {
    return 0;
}

void MaurerXCarEvolution1000TrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("base:data/coasterstyles/maurer_xcar_evo/maurer_xcar_evo_brake"));
    apply_brake_consts(info, "maurer_evo", FIRST_BRAKE_TYPE_NAME);
}

void MaurerXCarEvolution1000TrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("base:data/coasterstyles/maurer_xcar_evo/maurer_xcar_evo_eddybrake"));
    apply_brake_consts(info, "maurer_evo", SECOND_BRAKE_TYPE_NAME);
}

void MaurerXCarEvolution1000TrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("base:data/coasterstyles/maurer_xcar_evo/maurer_xcar_evo_tire"));
    apply_transport_consts(info, "maurer_evo", FIRST_TRANSPORT_TYPE_NAME);
}

void MaurerXCarEvolution1000TrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("base:data/coasterstyles/maurer_xcar_evo/maurer_xcar_evo_lim"));
    apply_transport_consts(info, "maurer_evo", SECOND_TRANSPORT_TYPE_NAME);
}

namespace {
using Point = engine::Vector3<float>;

constexpr std::int32_t EVOLUTION_FLANGE_COUNT = 8;

constexpr BoxBeamOption beam_options_level_zero = BoxBeamOption::noisy_texture | BoxBeamOption::octagonal;

constexpr BoxBeamOption beam_options_level_one = BoxBeamOption::noisy_texture | BoxBeamOption::chamfered;

constexpr BoxBeamOption beam_options_other_levels = BoxBeamOption::noisy_texture;

constexpr BoxBeamOption side_beam_options = BoxBeamOption::noisy_texture | BoxBeamOption::start_cap | BoxBeamOption::end_cap;

constexpr float FLANGE_DEPTH = -0.87f;

constexpr float FLANGE_RADIUS = 0.161f;

constexpr float FLANGE_INNER_RADIUS = 0.115f;

constexpr float TIE_REACH = 0.35f;

constexpr float TIE_DEPTH = -0.014f;

constexpr float TIE_DROP = -0.05f;

constexpr float SIDE_REACH = -0.21f;

constexpr float MIDDLE_REACH = 0.5f;

constexpr float BRACE_RADIUS = 0.042f;

constexpr float BRACE_REACH = 0.39f;

constexpr float BRACE_DEPTH = -0.03f;

constexpr float STRUT_REACH = 0.3552f;

constexpr float STRUT_DEPTH = -0.9f;

constexpr float STRUT_RISE = 0.04f;

constexpr float STRUT_DROP = -0.04f;

BoltFlangeParameters evolution_flange_parameters() {
    return {.start_angle = engine::radians(90.0f),
            .bolt_size = 0.0f,
            .diameter_override = 0.1f,
            .reversed = false,
            .adds_wedge_heads = false,
            .places_bolts = true,
            .skips_plate = false,
            .sinks_into_tube = false,
            .low_render_layer = false,
            .overrides_diameter = false};
}

struct EvolutionStep {
    TrackStyle const& track_style;
    TrackMeshContext* context;
    engine::Matrix4x3rm<float> inverse;
    BoxBeamOption beam_options;

    Point locate(engine::Matrix4x3rm<float> const& frame, Point const& point) const {
        return transformed_point(inverse, transformed_point(frame, point));
    }

    void tube(Point const& from, Point const& to, bool with_up_vectors, Point const& start_up, Point const& end_up, float radius) const {
        context->add_context_tube(context->output->tie_material(), &from, &to, with_up_vectors, &start_up, with_up_vectors, &end_up, radius);
    }

    void upright_tube(Point const& from, Point const& to, float radius) const {
        tube(from, to, true, {.x = 0.0f, .y = 0.0f, .z = 1.0f}, {.x = 0.0f, .y = 0.0f, .z = -1.0f}, radius);
    }

    void place_start_tie(ModelPlacementParameters const& parameters) const {
        engine::FilePath const path("base:data/coasterstyles/maurer_trackstyles/evo_tie_3t_start_best.lwo");
        track_style.place_model(context, &path, &parameters);
    }

    void place_tie_beam() const {
        auto* const material = context->output->tie_material();
        auto const options = beam_options;
        Point const from = {.x = -TIE_REACH, .y = TIE_DEPTH, .z = TIE_DROP};
        Point const to = {.x = TIE_REACH, .y = TIE_DEPTH, .z = TIE_DROP};
        context->add_context_box_beam(material, &options, &from, &to, 0.08f, 0.1f, 0.0f);
    }

    void place_side_beam() const {
        if (!context->anti_rollback && !context->chain_lift) {
            return;
        }
        if (context->level > TrackMeshLevel::high) {
            return;
        }
        auto* const material = context->output->tie_material();
        auto const options = side_beam_options;
        Point const from = {.x = SIDE_REACH, .y = 0.03f, .z = 0.0f};
        Point const to = {.x = SIDE_REACH, .y = 0.2f, .z = 0.0f};
        context->add_context_box_beam(material, &options, &from, &to, 0.22f, 0.04f, 0.0f);
    }
};

void build_odd_step(EvolutionStep const& step) {
    auto const* const context = step.context;
    auto const second_last = context->step_count - 2;
    auto const first_close = context->step_index == 1 && context->first_requested;
    auto const first_point = step.locate(context->start_frame, {.x = -MIDDLE_REACH, .y = 0.0f, .z = first_close ? -0.16f : -0.08f});
    auto const second_close = context->step_index == second_last && context->second_requested;
    auto const second_point = step.locate(context->end_frame, {.x = MIDDLE_REACH, .y = 0.0f, .z = second_close ? 0.16f : 0.08f});
    step.tube(first_point, second_point, true, {.x = -1.0f, .y = 0.0f, .z = 0.0f}, {.x = 1.0f, .y = 0.0f, .z = 0.0f}, BRACE_RADIUS);
    if (context->step_index == second_last || (context->step_index & 2) != 0) {
        auto const first_from = step.locate(context->start_frame, {.x = -STRUT_REACH, .y = 0.0f, .z = 0.0f});
        auto const first_to = step.locate(context->end_frame, {.x = 0.0f, .y = STRUT_DEPTH, .z = STRUT_RISE});
        step.upright_tube(first_from, first_to, BRACE_RADIUS);
        auto const second_from = step.locate(context->start_frame, {.x = STRUT_REACH, .y = 0.0f, .z = 0.0f});
        auto const second_to = step.locate(context->end_frame, {.x = 0.0f, .y = STRUT_DEPTH, .z = STRUT_RISE});
        step.upright_tube(second_from, second_to, BRACE_RADIUS);
        return;
    }
    auto const first_to = step.locate(context->end_frame, {.x = -STRUT_REACH, .y = 0.0f, .z = 0.0f});
    auto const first_from = step.locate(context->start_frame, {.x = 0.0f, .y = STRUT_DEPTH, .z = STRUT_DROP});
    step.upright_tube(first_from, first_to, BRACE_RADIUS);
    auto const second_to = step.locate(context->end_frame, {.x = STRUT_REACH, .y = 0.0f, .z = 0.0f});
    auto const second_from = step.locate(context->start_frame, {.x = 0.0f, .y = STRUT_DEPTH, .z = STRUT_DROP});
    step.upright_tube(second_from, second_to, BRACE_RADIUS);
}
}

void MaurerXCarEvolution1000TrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    auto const is_start = context->at_piece_start;
    auto const is_end = context->at_piece_end;
    auto const value = context->previous_slot;
    auto const kind = context->current_slot;
    auto const next_kind = context->next_slot;
    auto beam_options = beam_options_other_levels;
    if (context->level == TrackMeshLevel::high) {
        beam_options = beam_options_level_one;
    }
    if (context->level == TrackMeshLevel::highest) {
        beam_options = beam_options_level_zero;
    }
    auto const* const top = context->builder->top_matrix();
    auto inverse = top != nullptr ? *top : engine::Matrix4x3rm<float>::identity();
    if (top != nullptr) {
        inverse.invert_rigid();
    }
    EvolutionStep const step = {.track_style = *this, .context = mutable_context, .inverse = inverse, .beam_options = beam_options};
    if ((context->step_index & 1) != 0) {
        build_odd_step(step);
        return;
    }
    if (is_start) {
        auto const flange = evolution_flange_parameters();
        if (value == kind) {
            mutable_context->place_nut_flange(EVOLUTION_FLANGE_COUNT, context->output->main_material(), &flange, 0.0f, FLANGE_DEPTH, 0.0f,
                                              FLANGE_RADIUS, FLANGE_INNER_RADIUS);
        }
        ModelPlacementParameters parameters;
        parameters.places_bolts = !context->open_start;
        step.place_start_tie(parameters);
        step.place_tie_beam();
        step.place_side_beam();
        return;
    }
    if (is_end) {
        auto const flange = evolution_flange_parameters();
        if (kind == next_kind) {
            mutable_context->place_bolt_flange(EVOLUTION_FLANGE_COUNT, context->output->main_material(), &flange, 0.0f, FLANGE_DEPTH, 0.0f,
                                               FLANGE_RADIUS, FLANGE_INNER_RADIUS);
        }
        ModelPlacementParameters parameters;
        parameters.places_bolts = !context->open_end;
        parameters.first_bolt_option = true;
        parameters.rotated_half_turn = true;
        step.place_start_tie(parameters);
        step.place_tie_beam();
        step.place_side_beam();
        return;
    }
    if (context->at_first_step && context->first_range_type == TrackAttachmentType::rail_connector_tie_gap) {
        return;
    }
    if (context->at_last_step && context->second_range_type == TrackAttachmentType::rail_connector_tie_gap) {
        return;
    }
    step.tube({.x = MIDDLE_REACH, .y = 0.0f, .z = 0.0f}, {.x = -MIDDLE_REACH, .y = 0.0f, .z = 0.0f}, false, {.x = 0.0f, .y = 0.0f, .z = 1.0f},
              {.x = 0.0f, .y = 0.0f, .z = -1.0f}, 0.058f);
    if ((context->step_index & 3) == 0) {
        auto const foot = Point{.x = 0.0f, .y = -0.87f, .z = 0.0f};
        step.tube(foot, {.x = -BRACE_REACH, .y = BRACE_DEPTH, .z = 0.0f}, true, {.x = 0.0f, .y = 1.0f, .z = 0.0f}, {.x = 0.0f, .y = -1.0f, .z = 0.0f},
                  BRACE_RADIUS);
        step.tube(foot, {.x = BRACE_REACH, .y = BRACE_DEPTH, .z = 0.0f}, true, {.x = 0.0f, .y = 1.0f, .z = 0.0f}, {.x = 0.0f, .y = -1.0f, .z = 0.0f},
                  BRACE_RADIUS);
    }
    step.place_side_beam();
}

MaurerXCarEvolution1000TrackStyle::MaurerXCarEvolution1000TrackStyle() : TrackStyle(TrackStyleId::maurer_x_car_evolution_1000, 1.0) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("trackstyles/maurer_xcar_evo_trackstyle.xml"));
    core.cross_tie_run_step =0.005;
    rail_points[0] = {.x = static_cast<float>((core.track_width * 0.5)), .y = 0.0f};
    rail_points[1] = {.x = 0.0f, .y = -0.87f};
    rail_points[2] = {.x = static_cast<float>((core.track_width * -0.5)), .y = 0.0f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(0, "Standard");
    spine_type->kind = RailConnectorPlacementType::four_tube_flanged_connector;
    spine_type->weight = 1.0f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::four_tube_flanged_connector, 0.08, 0.12, 0.0);
}
}
