#include "nolimits/intamin900_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::array<std::array<std::int8_t, 4>, 6> RAIL_PAIR_INDICES = {{
    {0, 1, 2, -1},
    {0, 2, 3, 4},
    {0, 2, -1, -1},
    {0, 2, -1, -1},
    {0, 2, 5, -1},
    {0, 2, 5, 6},
}};

constexpr std::array INTAMIN_CENTER_OFFSETS = {
    -0x1.f5c28e8f5c28fp-1, -0.08, -0.08,
    -0.5, -1.08,
};

constexpr double INTAMIN_DEFAULT_CENTER_OFFSET = -0x1.b803468f5c28fp-1;

constexpr float TUBE_RADIUS = 0.06985f;

constexpr float WIDE_TUBE_RADIUS = 0.2f;

std::uint32_t clamped_rail_slot(std::int32_t slot) {
    return static_cast<std::uint32_t>(slot) > 5 ? 2 : static_cast<std::uint32_t>(slot);
}
}

engine::Vector2<float> const*Intamin900TrackStyle::rail_position(std::uint32_t index, std::int32_t slot) const {
    if (index > 3) {
        return nullptr;
    }
    auto const pair = RAIL_PAIR_INDICES[clamped_rail_slot(slot)][index];
    if (pair < 0) {
        return nullptr;
    }
    return &rail_points[static_cast<std::size_t>(pair)];
}

engine::Vector3<double> Intamin900TrackStyle::center_offset(Segment const* segment, std::int32_t) const {
    auto const index = static_cast<std::uint32_t>(mapped_slot(segment) - 1);
    auto const offset = index <= 4 ? INTAMIN_CENTER_OFFSETS[index] : INTAMIN_DEFAULT_CENTER_OFFSET;
    return {.x = 0, .y = !core.inverted ? offset : -offset, .z = 0};
}

void Intamin900TrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const {
    auto const pair = [&](std::size_t index) { return &rail_points[index]; };
    switch (clamped_rail_slot(slot)) {
    case 0:
        stack->add_line(pair(0), pair(1));
        stack->add_line(pair(1), pair(2));
        stack->add_line(pair(2), pair(0));
        return;
    case 1:
        stack->add_line(pair(0), pair(2));
        stack->add_line(pair(2), pair(4));
        stack->add_line(pair(4), pair(3));
        stack->add_line(pair(3), pair(0));
        return;
    case 4:
        stack->add_line(pair(0), pair(2));
        stack->add_line(pair(0), pair(5));
        stack->add_line(pair(5), pair(2));
        return;
    case 5:
        stack->add_line(pair(0), pair(2));
        stack->add_line(pair(0), pair(5));
        stack->add_line(pair(5), pair(2));
        stack->add_line(pair(5), pair(6));
        return;
    default:
        stack->add_line(pair(0), pair(2));
        return;
    }
}

void Intamin900TrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                               TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                               double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto const sign = !core.inverted ? 1.0f : -1.0f;
    auto const previous_slot = context->previous_slot;
    auto const current_slot = context->current_slot;
    auto const next_slot = context->next_slot;
    auto const start_flags = current_slot == previous_slot ? TubeFlag::spine : TubeFlag::spine | TubeFlag::start_cap;
    auto const tube_flags = current_slot == next_slot ? start_flags : (start_flags | TubeFlag::end_cap);
    auto const add_tube = [&](TubeFlag flags_value, float radius, float width, float third_scale) {
        auto flags = flags_value;
        lod_set.set().add_tube_lods(job_state, table, track, context, &flags, piece_length, piece_start, piece_end, radius, width,
                                    third_scale, 0.0, 0.0);
    };
    add_tube(TubeFlag::rail, TUBE_RADIUS, -0.45f, 0.0f);
    add_tube(TubeFlag::mirrored_rail, TUBE_RADIUS, 0.45f, 0.0f);
    switch (static_cast<std::uint32_t>(current_slot)) {
    case 0:
        add_tube(tube_flags, TUBE_RADIUS, 0.0f, sign * -0.7794f);
        break;
    case 1: {
        auto const third_scale = sign * -0.9f;
        add_tube(tube_flags, TUBE_RADIUS, -0.45f, third_scale);
        add_tube(tube_flags, TUBE_RADIUS, 0.45f, third_scale);
        break;
    }
    case 4:
        add_tube(tube_flags, WIDE_TUBE_RADIUS, 0.0f, sign * -0.4f);
        break;
    case 5:
        add_tube(tube_flags, WIDE_TUBE_RADIUS, 0.0f, sign * -0.4f);
        add_tube(tube_flags, WIDE_TUBE_RADIUS, 0.0f, sign * -0.98f);
        break;
    default:
        break;
    }
    auto cross_tie_flags = (static_cast<std::uint32_t>(current_slot) & 0xfffffffe) == 4
                               ? CrossTieFlag::level_one | CrossTieFlag::level_two | CrossTieFlag::odd_step_count | CrossTieFlag::level_zero_color_map
                               : CrossTieFlag::odd_step_count | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;
    auto const weight = spine_weight(segment);
    auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
    segment_object->add_cross_ties(job_state, table, track,
                                   const_cast<Segment*>(segment), context, &cross_tie_flags, nullptr, piece_length, piece_start, piece_end,
                                   static_cast<double>(weight * 0.5f), 0.0);
    track->attach_lod_set(job_state, table, &lod_set.set());
}

void Intamin900TrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "int_900", FIRST_BRAKE_TYPE_NAME);
}

void Intamin900TrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("base:data/coasterstyles/int_hyper/hyper_lim");
    apply_brake_consts(info, "int_900", SECOND_BRAKE_TYPE_NAME);
}

void Intamin900TrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "int_900", FIRST_TRANSPORT_TYPE_NAME);
}

void Intamin900TrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("base:data/coasterstyles/int_hyper/hyper_lim");
    apply_transport_consts(info, "int_900", SECOND_TRANSPORT_TYPE_NAME);
}

namespace {
constexpr std::array<std::int32_t, 6> SLOT_GROUPS = {1, 1, 1, 1, 2, 2};

constexpr BoxBeamOption beam_options_level_zero = BoxBeamOption::noisy_texture | BoxBeamOption::octagonal;

constexpr BoxBeamOption beam_options_level_one = BoxBeamOption::noisy_texture | BoxBeamOption::chamfered;

constexpr BoxBeamOption beam_options_other_levels = BoxBeamOption::noisy_texture;

constexpr std::int32_t AUXPIPE_FREE_STEPS = 3;

constexpr float BRACE_RADIUS = 0.033f;

constexpr float BRACE_BEAM_SIZE = 0.08f;

constexpr float BRACE_REACH = 0.34f;

constexpr float BRACE_RISE = 0.04f;

constexpr float FLAT_BRACE_RISE = 0.03f;

constexpr float INNER_BRACE_REACH = 0.28f;

constexpr float OUTER_CAP_REACH = 0.31f;

constexpr float CAP_REACH = 0.32f;

constexpr float LOW_BRACE_DEPTH = -0.9f;

constexpr float CAP_BRACE_DEPTH = -0.7794f;

constexpr float BOLT_REACH = 0.333f;

constexpr float BOLT_HEIGHT = 0.11f;

constexpr float BOLT_SPREAD = 0.027f;

constexpr float EDGE_BOLT_REACH = 0.35f;

constexpr float EDGE_BOLT_FIRST_DEPTH = -0.877f;

constexpr float EDGE_BOLT_SECOND_DEPTH = -0.923f;

constexpr float EDGE_BOLT_HEIGHT = 0.1f;

constexpr float EDGE_BOLT_SPREAD = 0.018f;

constexpr float TIE_BEAM_REACH = 0.3f;

constexpr float TIE_BEAM_DEPTH = -0.02f;

constexpr float RANGE_END_HEIGHT = -0.05f;

constexpr float TIE_BEAM_WIDTH = 0.07f;

constexpr float TIE_BEAM_THICKNESS = 0.1f;

constexpr float FRAME_BEAM_SIZE = 0.09f;

constexpr float WIDE_BEAM_REACH = 0.45f;

constexpr float WIDE_BEAM_SIZE = 0.1f;

constexpr float SLIM_BEAM_REACH = 0.345f;

constexpr float SLIM_BEAM_END_REACH = 0.015f;

constexpr float SLIM_BEAM_SIZE = 0.065f;

constexpr float SLIM_RANGE_END_HEIGHT = -0.057499997f;

constexpr std::int32_t FLANGE_COUNT = 6;

constexpr float FLANGE_HEIGHT = -0.7794f;

constexpr float FLANGE_RADIUS = 0.14f;

constexpr float FLANGE_INNER_RADIUS = 0.06985f;

constexpr std::int32_t OUTER_RING_COUNT = 0x14;

constexpr std::int32_t INNER_RING_COUNT = 0xc;

constexpr float RING_DEPTH = -0.4f;

constexpr float OUTER_RING_DEPTH = -0.98f;

constexpr float RING_HEIGHT = 0.06f;

constexpr float RING_RADIUS = 0.255f;

constexpr float RING_SPREAD = 0.027f;

using Point = engine::Vector3<float>;

struct StepState {
    TrackStyle const& track_style;
    TrackMeshContext* context;
    engine::Matrix4x3rm<float> inverse;
    float sign;
    BoxBeamOption beam_options;
    bool previous_rocket;
    bool next_rocket;
    bool start_group_matches;
    bool end_group_matches;

    Point corner(engine::Matrix4x3rm<float> const& frame, float x, float y, float z) const {
        return transformed_point(inverse, transformed_point(frame, {.x = x, .y = y, .z = z}));
    }

    void tube(Point const& from, Point const& to, float radius) const {
        auto* const material = context->output->tie_material();
        Point const start_up = {.x = 0.0f, .y = 0.0f, .z = 1.0f};
        Point const end_up = {.x = 0.0f, .y = 0.0f, .z = -1.0f};
        context->add_context_tube(material, &from, &to, true, &start_up, true, &end_up, radius);
    }

    void beam(Point const& from, Point const& to, float width, float height) const {
        auto* const material = context->output->tie_material();
        auto const options = beam_options;
        context->add_context_box_beam(material, &options, &from, &to, width, height, 0.0f);
    }

    void braced_beam(Point const& from, Point const& to) const {
        auto* const material = context->output->tie_material();
        auto const options = beam_options;
        Point const start_up = {.x = 0.0f, .y = 0.0f, .z = 1.0f};
        Point const end_up = {.x = 0.0f, .y = 0.0f, .z = -1.0f};
        context->add_context_box_beam_with_up_vectors(material, &options, &from, &to, true, &start_up, true, &end_up, BRACE_BEAM_SIZE,
                                             BRACE_BEAM_SIZE, 0.0f);
    }

    void place_tie(char const* path_text, ModelPlacementParameters const& parameters) const {
        engine::FilePath const path(path_text);
        track_style.place_model(context, &path, &parameters);
    }

    void place_tie(char const* text) const {
        ModelPlacementParameters const parameters;
        place_tie(text, parameters);
    }

    void place_level_tie(char const* best, char const* good,
                         char const* normal) const {
        if (context->level == TrackMeshLevel::high) {
            place_tie(good);
            return;
        }
        if (context->level != TrackMeshLevel::highest) {
            place_tie(normal);
            return;
        }
        place_tie(best);
    }

    ModelPlacementParameters start_parameters() const {
        ModelPlacementParameters parameters;
        parameters.places_bolts = start_group_matches;
        return parameters;
    }

    ModelPlacementParameters end_parameters() const {
        ModelPlacementParameters parameters;
        parameters.places_bolts = end_group_matches;
        parameters.first_bolt_option = true;
        parameters.rotated_half_turn = true;
        return parameters;
    }

    static ModelPlacementParameters rotated_parameters() {
        ModelPlacementParameters parameters;
        parameters.first_bolt_option = true;
        parameters.rotated_half_turn = true;
        return parameters;
    }

    void place_cap_tube(engine::Matrix4x3rm<float> const& first_frame, engine::Matrix4x3rm<float> const& second_frame) const {
        auto const first = corner(first_frame, -BRACE_REACH, 0.0f, -FLAT_BRACE_RISE);
        auto const second = corner(second_frame, BRACE_REACH, 0.0f, FLAT_BRACE_RISE);
        tube(first, second, BRACE_RADIUS);
    }

    bool select_cap_frames(engine::Matrix4x3rm<float> const*& first_frame, engine::Matrix4x3rm<float> const*& second_frame) const {
        auto const first_is_cap = context->at_first_step && context->first_range_type == TrackAttachmentType::rail_connector_tie_gap;
        auto const second_is_cap = context->at_last_step && context->second_range_type == TrackAttachmentType::rail_connector_tie_gap;
        if (!first_is_cap && !second_is_cap) {
            return false;
        }
        first_frame = first_is_cap ? &context->first_range_frame : &context->frame;
        second_frame = second_is_cap ? &context->second_range_frame : &context->frame;
        return true;
    }

    void place_tie_bolts(bool rotated) const {
        auto const place_bolt = [&](float x, float y) {
            if (rotated) {
                context->place_rotated_half_turn(1, x, y, BOLT_HEIGHT, BOLT_SPREAD);
                return;
            }
            context->place(0, x, y, BOLT_HEIGHT, BOLT_SPREAD);
        };
        auto const first_row = sign * 0.014f;
        auto const second_row = sign * -0.07f;
        place_bolt(-BOLT_REACH, first_row);
        place_bolt(-BOLT_REACH, second_row);
        place_bolt(BOLT_REACH, first_row);
        place_bolt(BOLT_REACH, second_row);
    }

    void place_edge_bolts(bool rotated) const {
        auto const place_bolt = [&](float x, float y) {
            if (rotated) {
                context->place_rotated_half_turn(1, x, y, EDGE_BOLT_HEIGHT, EDGE_BOLT_SPREAD);
                return;
            }
            context->place(0, x, y, EDGE_BOLT_HEIGHT, EDGE_BOLT_SPREAD);
        };
        place_bolt(-EDGE_BOLT_REACH, EDGE_BOLT_FIRST_DEPTH);
        place_bolt(-EDGE_BOLT_REACH, EDGE_BOLT_SECOND_DEPTH);
        place_bolt(EDGE_BOLT_REACH, EDGE_BOLT_FIRST_DEPTH);
        place_bolt(EDGE_BOLT_REACH, EDGE_BOLT_SECOND_DEPTH);
    }

    void place_rotated_ring(std::int32_t count, float depth, float phase) const {
        context->place_rotated_half_turn_ring(count, 0.0f, sign * depth, RING_HEIGHT, RING_RADIUS, RING_SPREAD, phase);
    }

    void place_plain_ring(std::int32_t count, float depth, float phase) const {
        context->place_ring(count, 0.0f, sign * depth, RING_HEIGHT, RING_RADIUS, RING_SPREAD, phase);
    }

    static BoltFlangeParameters flange_parameters();
    void place_tie_beam(float height) const;
    void place_flat_beam() const;
    void build_slot_zero() const;
    void build_slot_one() const;
    void build_slot_two_or_three() const;
    void build_slot_four() const;
    void build_slot_five() const;
};

BoltFlangeParameters StepState::flange_parameters() {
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

void StepState::place_tie_beam(float height) const {
    beam({.x = -TIE_BEAM_REACH, .y = TIE_BEAM_DEPTH, .z = height}, {.x = TIE_BEAM_REACH, .y = TIE_BEAM_DEPTH, .z = height}, TIE_BEAM_WIDTH,
               TIE_BEAM_THICKNESS);
}

void StepState::place_flat_beam() const {
    beam({.x = -WIDE_BEAM_REACH, .y = 0.0f, .z = 0.0f}, {.x = WIDE_BEAM_REACH, .y = 0.0f, .z = 0.0f}, WIDE_BEAM_SIZE, 0.08f);
}

void place_frame_beams(StepState const& state, float height) {
    state.beam({.x = -INNER_BRACE_REACH, .y = 0.0f, .z = height}, {.x = -INNER_BRACE_REACH, .y = LOW_BRACE_DEPTH, .z = height}, FRAME_BEAM_SIZE,
               FRAME_BEAM_SIZE);
    state.beam({.x = INNER_BRACE_REACH, .y = 0.0f, .z = height}, {.x = INNER_BRACE_REACH, .y = LOW_BRACE_DEPTH, .z = height}, FRAME_BEAM_SIZE,
               FRAME_BEAM_SIZE);
    state.beam({.x = -WIDE_BEAM_REACH, .y = 0.0f, .z = height}, {.x = WIDE_BEAM_REACH, .y = 0.0f, .z = height}, WIDE_BEAM_SIZE, WIDE_BEAM_SIZE);
    state.beam({.x = -WIDE_BEAM_REACH, .y = LOW_BRACE_DEPTH, .z = height}, {.x = WIDE_BEAM_REACH, .y = LOW_BRACE_DEPTH, .z = height},
               WIDE_BEAM_SIZE, WIDE_BEAM_SIZE);
}

void place_slim_beams(StepState const& state, float height) {
    state.beam({.x = -SLIM_BEAM_REACH, .y = 0.0f, .z = height}, {.x = -SLIM_BEAM_END_REACH, .y = CAP_BRACE_DEPTH, .z = height}, SLIM_BEAM_SIZE,
               SLIM_BEAM_SIZE);
    state.beam({.x = SLIM_BEAM_REACH, .y = 0.0f, .z = height}, {.x = SLIM_BEAM_END_REACH, .y = CAP_BRACE_DEPTH, .z = height}, SLIM_BEAM_SIZE,
               SLIM_BEAM_SIZE);
}

void StepState::build_slot_zero() const {
    auto const& start_frame = context->start_frame;
    auto const& end_frame = context->end_frame;
    if ((context->step_index & 1) != 0) {
        auto const first = corner(start_frame, -BRACE_REACH, 0.0f, -BRACE_RISE);
        auto const second = corner(end_frame, BRACE_REACH, 0.0f, BRACE_RISE);
        tube(first, second, BRACE_RADIUS);
        auto const side_depth = sign * -0.08f;
        if ((context->step_index & 2) == 0) {
            auto const first_side = corner(end_frame, -OUTER_CAP_REACH, side_depth, FLAT_BRACE_RISE);
            auto const first_center = corner(start_frame, 0.0f, sign * CAP_BRACE_DEPTH, -BRACE_RISE);
            tube(first_center, first_side, BRACE_RADIUS);
            auto const second_side = corner(end_frame, OUTER_CAP_REACH, side_depth, FLAT_BRACE_RISE);
            auto const second_center = corner(start_frame, 0.0f, sign * CAP_BRACE_DEPTH, -BRACE_RISE);
            tube(second_center, second_side, BRACE_RADIUS);
            return;
        }
        auto const first_side = corner(start_frame, -OUTER_CAP_REACH, side_depth, -FLAT_BRACE_RISE);
        auto const first_center = corner(end_frame, 0.0f, sign * CAP_BRACE_DEPTH, BRACE_RISE);
        tube(first_side, first_center, BRACE_RADIUS);
        auto const second_side = corner(start_frame, OUTER_CAP_REACH, side_depth, -FLAT_BRACE_RISE);
        auto const second_center = corner(end_frame, 0.0f, sign * CAP_BRACE_DEPTH, BRACE_RISE);
        tube(second_side, second_center, BRACE_RADIUS);
        return;
    }
    float height = 0.0f;
    if (context->at_piece_start) {
        if (context->previous_slot == context->current_slot) {
            auto* const material = context->output->main_material();
            auto const parameters = flange_parameters();
            context->place_nut_flange(FLANGE_COUNT, material, &parameters, 0.0f, FLANGE_HEIGHT, 0.0f, FLANGE_RADIUS, FLANGE_INNER_RADIUS);
        }
        place_tie("base:data/coasterstyles/int_hyper/int_3t_start_best.lwo", start_parameters());
        place_tie_beam(RANGE_END_HEIGHT);
        height = SLIM_RANGE_END_HEIGHT;
    } else if (context->at_piece_end) {
        if (context->current_slot == context->next_slot) {
            auto* const material = context->output->main_material();
            auto const parameters = flange_parameters();
            context->place_bolt_flange(FLANGE_COUNT, material, &parameters, 0.0f, FLANGE_HEIGHT, 0.0f, FLANGE_RADIUS, FLANGE_INNER_RADIUS);
        }
        place_tie("base:data/coasterstyles/int_hyper/int_3t_start_best.lwo", end_parameters());
        place_tie_beam(-RANGE_END_HEIGHT);
        height = -SLIM_RANGE_END_HEIGHT;
    } else {
        place_flat_beam();
    }
    place_slim_beams(*this, height);
    engine::Matrix4x3rm<float> const* first_frame = nullptr;
    engine::Matrix4x3rm<float> const* second_frame = nullptr;
    if (!select_cap_frames(first_frame, second_frame)) {
        return;
    }
    auto const first = corner(*first_frame, -BRACE_REACH, 0.0f, -BRACE_RISE);
    auto const second = corner(*second_frame, BRACE_REACH, 0.0f, BRACE_RISE);
    tube(first, second, BRACE_RADIUS);
    auto const side_depth = static_cast<float>(static_cast<double>(sign) * -0.08);
    if ((context->step_index & 2) == 0) {
        auto const first_side = corner(*first_frame, -CAP_REACH, side_depth, BRACE_RISE);
        auto const first_center = corner(*second_frame, 0.0f, sign * CAP_BRACE_DEPTH, -BRACE_RISE);
        tube(first_center, first_side, BRACE_RADIUS);
        auto const second_side = corner(*first_frame, CAP_REACH, side_depth, BRACE_RISE);
        auto const second_center = corner(*second_frame, 0.0f, sign * CAP_BRACE_DEPTH, -BRACE_RISE);
        tube(second_center, second_side, BRACE_RADIUS);
        return;
    }
    auto const first_side = corner(*first_frame, -CAP_REACH, side_depth, -BRACE_RISE);
    auto const first_center = corner(*second_frame, 0.0f, sign * CAP_BRACE_DEPTH, BRACE_RISE);
    tube(first_side, first_center, BRACE_RADIUS);
    auto const second_side = corner(*first_frame, CAP_REACH, side_depth, -BRACE_RISE);
    auto const second_center = corner(*second_frame, 0.0f, sign * CAP_BRACE_DEPTH, BRACE_RISE);
    tube(second_side, second_center, BRACE_RADIUS);
}

void StepState::build_slot_one() const {
    auto const& start_frame = context->start_frame;
    auto const& end_frame = context->end_frame;
    if ((context->step_index & 1) != 0) {
        auto const first_side = sign * LOW_BRACE_DEPTH;
        auto const upper_depth = sign * -0.1f;
        auto const lower_depth = sign * -0.79999995f;
        if ((context->step_index & 2) == 0) {
            tube(corner(start_frame, BRACE_REACH, 0.0f, -BRACE_RISE), corner(end_frame, -BRACE_REACH, 0.0f, BRACE_RISE),
                       BRACE_RADIUS);
            tube(corner(start_frame, BRACE_REACH, first_side, -BRACE_RISE),
                       corner(end_frame, -BRACE_REACH, first_side, BRACE_RISE), BRACE_RADIUS);
            auto const first_end = corner(end_frame, -INNER_BRACE_REACH, upper_depth, BRACE_RISE);
            auto const first_start = corner(start_frame, -INNER_BRACE_REACH, lower_depth, -BRACE_RISE);
            braced_beam(first_start, first_end);
            auto const second_end = corner(end_frame, INNER_BRACE_REACH, upper_depth, BRACE_RISE);
            auto const second_start = corner(start_frame, INNER_BRACE_REACH, lower_depth, -BRACE_RISE);
            braced_beam(second_start, second_end);
            return;
        }
        tube(corner(start_frame, -BRACE_REACH, 0.0f, -BRACE_RISE), corner(end_frame, BRACE_REACH, 0.0f, BRACE_RISE),
                   BRACE_RADIUS);
        tube(corner(start_frame, -BRACE_REACH, first_side, -BRACE_RISE),
                   corner(end_frame, BRACE_REACH, first_side, BRACE_RISE), BRACE_RADIUS);
        auto const first_start = corner(start_frame, -INNER_BRACE_REACH, upper_depth, -BRACE_RISE);
        auto const first_end = corner(end_frame, -INNER_BRACE_REACH, lower_depth, BRACE_RISE);
        braced_beam(first_start, first_end);
        auto const second_start = corner(start_frame, INNER_BRACE_REACH, upper_depth, -BRACE_RISE);
        auto const second_end = corner(end_frame, INNER_BRACE_REACH, lower_depth, BRACE_RISE);
        braced_beam(second_start, second_end);
        return;
    }
    float height = 0.0f;
    if (context->at_piece_start) {
        place_tie("base:data/coasterstyles/int_hyper/int_3t_start_best.lwo", start_parameters());
        if (context->previous_slot == context->current_slot) {
            place_edge_bolts(true);
        }
        height = RANGE_END_HEIGHT;
    } else if (context->at_piece_end) {
        place_tie("base:data/coasterstyles/int_hyper/int_3t_start_best.lwo", end_parameters());
        if (context->current_slot == context->next_slot) {
            place_edge_bolts(false);
        }
        height = -RANGE_END_HEIGHT;
    }
    place_frame_beams(*this, height);
}

void StepState::build_slot_two_or_three() const {
    auto const& start_frame = context->start_frame;
    auto const& end_frame = context->end_frame;
    if ((context->step_index & 1) != 0) {
        if (context->current_slot != 2) {
            return;
        }
        auto const first = corner(start_frame, -BRACE_REACH, 0.0f, -FLAT_BRACE_RISE);
        auto const second = corner(end_frame, BRACE_REACH, 0.0f, FLAT_BRACE_RISE);
        tube(first, second, BRACE_RADIUS);
        return;
    }
    if (context->at_piece_start) {
        place_tie("base:data/coasterstyles/int_hyper/int_3t_start_best.lwo", start_parameters());
        beam({.x = -TIE_BEAM_REACH, .y = TIE_BEAM_DEPTH, .z = RANGE_END_HEIGHT}, {.x = TIE_BEAM_REACH, .y = TIE_BEAM_DEPTH, .z = RANGE_END_HEIGHT},
                   TIE_BEAM_WIDTH, TIE_BEAM_THICKNESS);
    } else if (context->at_piece_end) {
        place_tie("base:data/coasterstyles/int_hyper/int_3t_start_best.lwo", end_parameters());
        beam({.x = -TIE_BEAM_REACH, .y = TIE_BEAM_DEPTH, .z = -RANGE_END_HEIGHT},
                   {.x = TIE_BEAM_REACH, .y = TIE_BEAM_DEPTH, .z = -RANGE_END_HEIGHT}, TIE_BEAM_WIDTH, TIE_BEAM_THICKNESS);
    } else {
        place_flat_beam();
    }
    if (context->current_slot != 2) {
        return;
    }
    engine::Matrix4x3rm<float> const* first_frame = nullptr;
    engine::Matrix4x3rm<float> const* second_frame = nullptr;
    if (!select_cap_frames(first_frame, second_frame)) {
        return;
    }
    place_cap_tube(*first_frame, *second_frame);
}

void StepState::build_slot_four() const {
    auto const at_level_zero = context->level == TrackMeshLevel::highest;
    if (context->at_piece_start) {
        if (context->open_start) {
            return;
        }
        if (!(context->previous_slot == context->current_slot || previous_rocket)) {
            return;
        }
        if (at_level_zero) {
            place_tie("base:data/coasterstyles/int_doublespine/int_rocket_tie2_single_start_best.lwo");
        } else {
            place_tie("base:data/coasterstyles/int_doublespine/int_rocket_tie2_single_start_good.lwo");
        }
        place_rotated_ring(OUTER_RING_COUNT, RING_DEPTH, 0.5f);
        return;
    }
    if (context->at_piece_end) {
        if (context->open_end) {
            return;
        }
        if (!(context->current_slot == context->next_slot || next_rocket)) {
            return;
        }
        {
            auto const parameters = StepState::rotated_parameters();
            if (at_level_zero) {
                place_tie("base:data/coasterstyles/int_doublespine/int_rocket_tie2_single_start_best.lwo", parameters);
            } else {
                place_tie("base:data/coasterstyles/int_doublespine/int_rocket_tie2_single_start_good.lwo", parameters);
            }
            place_plain_ring(OUTER_RING_COUNT, RING_DEPTH, 0.5f);
        }
        return;
    }
    if ((context->step_index & 1) != 0) {
        return;
    }
    place_level_tie("base:data/coasterstyles/int_doublespine/int_rocket_tie2_best.lwo", "base:data/coasterstyles/int_doublespine/int_rocket_tie2_good.lwo", "base:data/coasterstyles/int_doublespine/int_rocket_tie2_normal.lwo");
}

void place_auxpipe_tie(StepState const& state) {
    auto* const context = state.context;
    auto const step = context->step_index;
    if ((step & 1) == 0) {
        return;
    }
    if (step >= AUXPIPE_FREE_STEPS && (step & 2) == 0 && step < context->step_count - AUXPIPE_FREE_STEPS) {
        return;
    }
    state.place_level_tie("base:data/coasterstyles/int_doublespine/int_rocket_tie2_auxpipe_best.lwo", "base:data/coasterstyles/int_doublespine/int_rocket_tie2_auxpipe_good.lwo", "base:data/coasterstyles/int_doublespine/int_rocket_tie2_auxpipe_normal.lwo");
}

void StepState::build_slot_five() const {
    auto const at_level_zero = context->level == TrackMeshLevel::highest;
    if (context->at_piece_start) {
        if (context->open_start) {
            return;
        }
        if (!(context->previous_slot == context->current_slot || previous_rocket)) {
            return;
        }
        if (previous_rocket) {
            if (at_level_zero) {
                place_tie("base:data/coasterstyles/int_doublespine/int_rocket_tie2_single_start_best.lwo");
            } else {
                place_tie("base:data/coasterstyles/int_doublespine/int_rocket_tie2_single_start_good.lwo");
            }
            place_rotated_ring(OUTER_RING_COUNT, RING_DEPTH, 0.5f);
            return;
        }
        if (at_level_zero) {
            place_tie("base:data/coasterstyles/int_doublespine/int_rocket_tie2_double_start_best.lwo");
        } else {
            place_tie("base:data/coasterstyles/int_doublespine/int_rocket_tie2_double_start_good.lwo");
        }
        place_rotated_ring(INNER_RING_COUNT, RING_DEPTH, 0.0f);
        place_rotated_ring(OUTER_RING_COUNT, OUTER_RING_DEPTH, 0.5f);
        return;
    }
    if (context->at_piece_end) {
        if (context->open_end) {
            return;
        }
        if (!(context->current_slot == context->next_slot || next_rocket)) {
            return;
        }
        {
            auto const parameters = StepState::rotated_parameters();
            if (next_rocket) {
                if (at_level_zero) {
                    place_tie("base:data/coasterstyles/int_doublespine/int_rocket_tie2_single_start_best.lwo", parameters);
                } else {
                    place_tie("base:data/coasterstyles/int_doublespine/int_rocket_tie2_single_start_good.lwo", parameters);
                }
            } else {
                if (at_level_zero) {
                    place_tie("base:data/coasterstyles/int_doublespine/int_rocket_tie2_double_start_best.lwo", parameters);
                } else {
                    place_tie("base:data/coasterstyles/int_doublespine/int_rocket_tie2_double_start_good.lwo", parameters);
                }
            }
        }
        if (next_rocket) {
            place_plain_ring(OUTER_RING_COUNT, RING_DEPTH, 0.5f);
            return;
        }
        place_plain_ring(INNER_RING_COUNT, RING_DEPTH, 0.0f);
        place_plain_ring(OUTER_RING_COUNT, OUTER_RING_DEPTH, 0.5f);
        return;
    }
    if ((context->step_index & 1) == 0) {
        place_level_tie("base:data/coasterstyles/int_doublespine/int_rocket_tie2_best.lwo", "base:data/coasterstyles/int_doublespine/int_rocket_tie2_good.lwo", "base:data/coasterstyles/int_doublespine/int_rocket_tie2_normal.lwo");
    }
    place_auxpipe_tie(*this);
}

BoxBeamOption beam_options_for_level(TrackMeshLevel level) {
    if (level == TrackMeshLevel::highest) {
        return beam_options_level_zero;
    }
    return level == TrackMeshLevel::high ? beam_options_level_one : beam_options_other_levels;
}
}

void Intamin900TrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    auto const previous_slot = context->previous_slot;
    auto const current_slot = context->current_slot;
    auto const next_slot = context->next_slot;
    auto const current_is_rocket = (current_slot & ~1) == 4;
    auto const previous_differs_rocket = previous_slot != current_slot && (previous_slot & ~1) == 4;
    auto const next_differs_rocket = current_slot != next_slot && (next_slot & ~1) == 4;
    auto const previous_rocket = previous_differs_rocket && current_is_rocket;
    auto const next_rocket = next_differs_rocket && current_is_rocket;
    auto const slot_group = [](std::int32_t slot) {
        return static_cast<std::uint32_t>(slot) > 5 ? 0 : SLOT_GROUPS[static_cast<std::size_t>(slot)];
    };
    auto const start_group_matches = context->at_piece_start && !context->open_start &&
                                     slot_group(current_slot) == slot_group(previous_slot);
    auto const end_group_matches = context->at_piece_end && !context->open_end &&
                                   slot_group(current_slot) == slot_group(next_slot);
    auto const beam_options = beam_options_for_level(context->level);
    auto* const builder = context->builder;
    auto const flipped = core.inverted;
    if (flipped) {
        auto rotation = engine::Matrix4x3rm<float>::identity();
        rotation.set_rotation_around_z(engine::radians(180.0f));
        builder->push_matrix();
        builder->multiply(rotation);
    }
    auto const* const top = builder->top_matrix();
    auto inverse = top != nullptr ? *top : engine::Matrix4x3rm<float>::identity();
    if (top != nullptr) {
        inverse.invert_rigid();
    }
    StepState const state = {.track_style = *this,
                             .context = mutable_context,
                             .inverse = inverse,
                             .sign = flipped ? -1.0f : 1.0f,
                             .beam_options = beam_options,
                             .previous_rocket = previous_rocket,
                             .next_rocket = next_rocket,
                             .start_group_matches = start_group_matches,
                             .end_group_matches = end_group_matches};
    if (previous_rocket || previous_slot == current_slot) {
        if (context->at_piece_start && !context->open_start && current_is_rocket) {
            state.place_tie_bolts(true);
        }
    }
    if (context->at_piece_end && !context->open_end && current_is_rocket &&
        (current_slot == next_slot || next_rocket)) {
        state.place_tie_bolts(false);
    }
    switch (current_slot) {
    case 0:
        state.build_slot_zero();
        break;
    case 1:
        state.build_slot_one();
        break;
    case 2:
    case 3:
        state.build_slot_two_or_three();
        break;
    case 4:
        state.build_slot_four();
        break;
    case 5:
        state.build_slot_five();
        break;
    default:
        break;
    }
    if (flipped) {
        builder->pop_matrix();
    }
}

namespace {
constexpr double RASC_TIE_LENGTH = 1.6f;

constexpr double RASC_HYPER_BRAKE_AND_TRANSPORT_LENGTH = 0.41;

constexpr double RASC_DIAGONAL_BRAKE_AND_TRANSPORT_LENGTH = 0.42;

constexpr double RASC_IMPULSE_TIE_LENGTH = 0x1.381d7dbf487fcp-1;

constexpr double RASC_IMPULSE_BRAKE_AND_TRANSPORT_LENGTH = 0.61;

constexpr double SPINE_DIAGONAL_SCALE = 0x1.4b9f559b3d07cp-2;

float signed_by_inverted(bool inverted, float positive) {
    return inverted ? positive : -positive;
}
}

Intamin900TrackStyle::Intamin900TrackStyle(TrackStyleId track_style_id) : TrackStyle(track_style_id, 0.9) {
    if (track_style_id == TrackStyleId::intamin_hyper || track_style_id == TrackStyleId::intamin_rocket) {
        load_style_file(engine::FilePath("int_hyper/trackstyle.xml"));
    } else if (track_style_id == TrackStyleId::intamin_impulse) {
        load_style_file(engine::FilePath("int_impulse/trackstyle.xml"));
    } else {
        engine::JobState job_state;
        engine::add_job_warning_formatted(job_state, "Unsupported track style id: %d", static_cast<std::int32_t>(track_style_id));
    }
    auto const track_width = core.track_width;
    auto const inverted = core.inverted;
    auto const half_width = static_cast<float>(track_width * 0.5);
    auto const negative_half_width = static_cast<float>(track_width * -0.5);
    auto const first_offset = signed_by_inverted(inverted, 0.9f);
    rail_points[0] = {.x = half_width, .y = 0.0f};
    rail_points[1] = {.x = 0.0f, .y = signed_by_inverted(inverted, 0.7794f)};
    rail_points[2] = {.x = negative_half_width, .y = 0.0f};
    rail_points[3] = {.x = half_width, .y = first_offset};
    rail_points[4] = {.x = negative_half_width, .y = first_offset};
    rail_points[5] = {.x = 0.0f, .y = signed_by_inverted(inverted, 0.4f)};
    rail_points[6] = {.x = 0.0f, .y = signed_by_inverted(inverted, 0.98f)};
    core.reset_spine_types();
    auto const mirrored = core.inverted;
    auto* spine_type = core.set_spine_type(0, "3 Pipe Track");
    spine_type->kind = mirrored ? RailConnectorPlacementType::int_900_three_tube_flanged_mirrored : RailConnectorPlacementType::int_900_three_tube_flanged;
    spine_type->weight = 0.8f;
    spine_type = core.set_spine_type(1, "4 Pipe Track");
    spine_type->kind = mirrored ? RailConnectorPlacementType::int_900_four_tube_flanged_mirrored : RailConnectorPlacementType::int_900_four_tube_flanged;
    spine_type->scale = 0x1.381d7dbf487fcp-1;
    spine_type->weight = 0.8f;
    spine_type = core.set_spine_type(2, "2 Pipe Track (with Diagonals)");
    spine_type->kind = mirrored ? RailConnectorPlacementType::int_900_two_tube_second : RailConnectorPlacementType::int_900_two_tube;
    spine_type->scale = SPINE_DIAGONAL_SCALE;
    spine_type->weight = 0.8f;
    spine_type = core.set_spine_type(3, "2 Pipe Track");
    spine_type->kind = mirrored ? RailConnectorPlacementType::int_900_two_tube_second : RailConnectorPlacementType::int_900_two_tube;
    spine_type->scale = SPINE_DIAGONAL_SCALE;
    spine_type->weight = 0.8f;
    if (track_style_id == TrackStyleId::intamin_rocket) {
        core.set_spine_type(4, "Modern Single Spine")->weight = 0.78f;
        core.set_spine_type(5, "Modern Double Spine")->weight = 0.78f;
    }
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::int_900_three_tube_flanged, RASC_TIE_LENGTH, RASC_HYPER_BRAKE_AND_TRANSPORT_LENGTH, 0.0);
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::int_900_three_tube_flanged_mirrored, RASC_TIE_LENGTH, RASC_HYPER_BRAKE_AND_TRANSPORT_LENGTH, 0.0);
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::int_900_two_tube, RASC_TIE_LENGTH, RASC_DIAGONAL_BRAKE_AND_TRANSPORT_LENGTH, 0.0);
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::int_900_two_tube_second, RASC_TIE_LENGTH, RASC_DIAGONAL_BRAKE_AND_TRANSPORT_LENGTH, 0.0);
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::int_900_four_tube_flanged, RASC_IMPULSE_TIE_LENGTH, RASC_IMPULSE_BRAKE_AND_TRANSPORT_LENGTH, 0.0);
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::int_900_four_tube_flanged_mirrored, RASC_IMPULSE_TIE_LENGTH, RASC_IMPULSE_BRAKE_AND_TRANSPORT_LENGTH, 0.0);
}

Intamin900TrackStyle::~Intamin900TrackStyle() = default;
}
