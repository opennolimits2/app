#include "nolimits/mack_launch_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/graph_tools.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/box_spine_settings.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/cross_tie_flag.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>

namespace nolimits {
namespace {
using Point = engine::Vector3<float>;

using Frame = engine::Matrix4x3rm<float>;

constexpr float FLANGE_HEIGHT = -0.75f;

constexpr float FLANGE_RADIUS = 0.18f;

constexpr float FLANGE_INNER_RADIUS = 0.07f;

constexpr float CAP_LIFT = 0.065f;

constexpr float LIFT_END_SHIFT = 0.051f;

constexpr float NARROW_WIDTH = 0.32f;

constexpr float WIDE_WIDTH = 0.355f;

constexpr float ROTATED_OUTER_Y = -0.103f;

constexpr float OUTER_Y = -0.622f;

constexpr float EDGE_X = 0.078f;

constexpr float HALF = 0.5f;

constexpr float NARROW_OFFSET = 0.04f;

constexpr float NARROW_SCALE = 0.90999997f;

constexpr float CENTER_PROBE_X = 0.3895819f;

constexpr float TUBE_RADIUS = 0.06985f;

constexpr float RAIL_OFFSET = 0.53f;

constexpr float SPINE_OFFSET = -0.75f;

constexpr double SPINE_EXTENT_GROWTH = 0.005;

constexpr float TRANSFER_TIE_SPACING = 0.67f;

constexpr std::int32_t STANDARD_SLOT = 0;

constexpr std::int32_t TWO_PIPE_SLOT = 1;

constexpr std::int32_t TWO_PIPE_DIAGONAL_SLOT = 2;

constexpr std::int32_t TRANSFER_SLOT = 3;

constexpr std::int32_t LIFT_SLOT = 4;

BoltFlangeParameters flange_parameters() {
    return {.start_angle = engine::radians(90.0f),
            .bolt_size = 0.0f,
            .diameter_override = 0.03f,
            .reversed = false,
            .adds_wedge_heads = false,
            .places_bolts = true,
            .skips_plate = false,
            .sinks_into_tube = false,
            .low_render_layer = false,
            .overrides_diameter = true};
}
}

Frame MackLaunchTrackStyle::side_diagonal_frame(Frame const* from_frame, Frame const* to_frame, bool first_narrow, bool second_narrow, bool rotated,
                                                 bool positive) {
    auto const side_x = positive ? -EDGE_X : EDGE_X;
    auto const first_width = first_narrow ? NARROW_WIDTH : WIDE_WIDTH;
    auto const second_width = second_narrow ? NARROW_WIDTH : WIDE_WIDTH;
    auto const first_x = positive ? -first_width : first_width;
    auto const second_x = positive ? -second_width : second_width;
    Point const start = rotated ? Point{.x = first_x, .y = ROTATED_OUTER_Y, .z = 0.0f} : Point{.x = side_x, .y = OUTER_Y, .z = 0.0f};
    Point const end = rotated ? Point{.x = side_x, .y = OUTER_Y, .z = 0.0f} : Point{.x = second_x, .y = ROTATED_OUTER_Y, .z = 0.0f};
    auto matrix = *from_frame;
    matrix.translate_locally(start.x, start.y, 0.0f);
    auto const start_world = transformed_point(*from_frame, start);
    auto const end_world = transformed_point(*to_frame, end);
    auto const dx = end_world.x - start_world.x;
    auto const dy = end_world.y - start_world.y;
    auto const dz = end_world.z - start_world.z;
    auto const half_dx = dx * HALF;
    auto const half_dy = dy * HALF;
    auto const half_dz = dz * HALF;
    matrix.rows[0][3] = half_dx + matrix.rows[0][3];
    matrix.rows[1][3] = half_dy + matrix.rows[1][3];
    matrix.rows[2][3] = half_dz + matrix.rows[2][3];
    auto const scale = std::sqrt(dz * dz + (dx * dx + dy * dy)) / 1.18f;
    auto inverse = *from_frame;
    inverse.invert_rigid();
    auto const local = inverse.rotate_vector({.x = dx, .y = dy, .z = dz});
    auto const depth = std::fabs(local.z);
    matrix.rotate_locally_around_y(std::atan2(-local.x, depth));
    matrix.rotate_locally_around_x(std::atan2(local.y, depth));
    matrix.rows[0][2] = scale * matrix.rows[0][2];
    matrix.rows[1][2] = scale * matrix.rows[1][2];
    matrix.rows[2][2] = scale * matrix.rows[2][2];
    matrix.rotate_locally_around_z(positive ? engine::radians(27.5f) : -engine::radians(27.5f));
    return matrix;
}

void MackLaunchTrackStyle::build_diagonal_tie_step(TrackMeshContext const* context, bool rotated, bool first_narrow, bool second_narrow,
                                                     Frame const* from_frame, Frame const* to_frame, bool places_center_diagonal,
                                                     bool places_side_diagonals) const {
    auto const frame_dx = to_frame->rows[0][3] - from_frame->rows[0][3];
    auto const frame_dy = to_frame->rows[1][3] - from_frame->rows[1][3];
    auto const frame_dz = to_frame->rows[2][3] - from_frame->rows[2][3];
    auto const distance = std::sqrt(frame_dz * frame_dz + (frame_dx * frame_dx + frame_dy * frame_dy));
    if (!(distance >= 0.4f)) {
        return;
    }
    auto* const builder = context->builder;
    if (places_side_diagonals) {
        ModelPlacementParameters parameters;
        parameters.rotated_half_turn = rotated;
        for (auto const positive : {true, false}) {
            auto const side_frame = side_diagonal_frame(from_frame, to_frame, first_narrow, second_narrow, rotated, positive);
            builder->push_matrix();
            builder->set_matrix(side_frame);
            place_diagonal_c_model(context, parameters);
            builder->pop_matrix();
        }
    }
    if (!places_center_diagonal) {
        return;
    }
    auto const first_offset = first_narrow ? NARROW_OFFSET : 0.0f;
    auto const first_scale = first_narrow ? NARROW_SCALE : 1.0f;
    auto const both_narrow = first_narrow && second_narrow;
    auto const narrow_shift = both_narrow ? 0.0f : -NARROW_OFFSET;
    auto const narrow_factor = both_narrow ? 0.82f : NARROW_SCALE;
    auto const shift = second_narrow ? narrow_shift : first_offset;
    auto const width_factor = second_narrow ? narrow_factor : first_scale;
    auto const length_scale = distance * 0.9846949f;
    Frame center;
    engine::GraphTools::slerp_frames<float>(center, *from_frame, *to_frame, HALF);
    auto const first_probe = transformed_point(*from_frame, {.x = -CENTER_PROBE_X, .y = 0.0f, .z = 0.0f});
    auto const first_probe_z = first_probe.z * HALF;
    auto const second_probe = transformed_point(*to_frame, {.x = CENTER_PROBE_X, .y = 0.0f, .z = 0.0f});
    auto const first_probe_x = first_probe.x * HALF;
    auto const first_probe_y = first_probe.y * HALF;
    auto const second_probe_x = second_probe.x * HALF;
    auto const second_probe_y = second_probe.y * HALF;
    auto const second_probe_z = second_probe.z * HALF;
    Point const middle = {.x = first_probe_x + second_probe_x, .y = first_probe_y + second_probe_y, .z = first_probe_z + second_probe_z};
    auto inverse = center;
    center.invert_affine_into(inverse);
    auto const local_middle = transformed_point(inverse, middle);
    center.translate_locally(shift + local_middle.x, local_middle.y, local_middle.z);
    center.rows[0][0] = width_factor * center.rows[0][0];
    center.rows[0][2] = length_scale * center.rows[0][2];
    center.rows[1][0] = width_factor * center.rows[1][0];
    center.rows[1][2] = length_scale * center.rows[1][2];
    center.rows[2][0] = width_factor * center.rows[2][0];
    center.rows[2][2] = length_scale * center.rows[2][2];
    builder->push_matrix();
    builder->set_matrix(center);
    place_diagonal_b_model(context);
    builder->pop_matrix();
}

BoxBeamOption MackLaunchTrackStyle::tie_beam_options(TrackMeshLevel level) {
    if (level == TrackMeshLevel::highest) {
        return BoxBeamOption::noisy_texture | BoxBeamOption::octagonal;
    }
    if (level == TrackMeshLevel::high) {
        return BoxBeamOption::noisy_texture | BoxBeamOption::chamfered;
    }
    return BoxBeamOption::noisy_texture;
}

void MackLaunchTrackStyle::build_end_tie(TrackMeshContext const* context, bool at_end) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    auto const options = tie_beam_options(context->level);
    auto const current_slot = context->current_slot;
    auto const adjacent_slot = at_end ? context->next_slot : context->previous_slot;
    auto const end_height = at_end ? CAP_LIFT : -CAP_LIFT;
    ModelPlacementParameters parameters;
    if (at_end) {
        parameters.places_bolts = !context->open_end && adjacent_slot != TRANSFER_SLOT;
        parameters.first_bolt_option = true;
        parameters.rotated_half_turn = true;
    } else {
        parameters.places_bolts = !context->open_start && adjacent_slot != TRANSFER_SLOT;
    }
    if (current_slot != TRANSFER_SLOT) {
        place_start_model(context, parameters);
        if (current_slot != LIFT_SLOT) {
            Point const from = {.x = -0.392f, .y = -0.005f, .z = end_height};
            Point const to = {.x = 0.392f, .y = -0.005f, .z = end_height};
            context->add_context_box_beam(context->output->tie_material(), &options, &from, &to, 0.072f, 0.09f, 0.0f);
        }
    }
    if (current_slot == STANDARD_SLOT && adjacent_slot == STANDARD_SLOT) {
        place_best_or_good(context, "macklaunch_tie_start_flange_best.lwo", "macklaunch_tie_start_flange_good.lwo", parameters);
        auto const flange = flange_parameters();
        if (at_end) {
            mutable_context->place_bolt_flange(0, context->output->main_material(), &flange, 0.0f, FLANGE_HEIGHT, 0.0f, FLANGE_RADIUS,
                                               FLANGE_INNER_RADIUS);
        } else {
            mutable_context->place_nut_flange(0, context->output->main_material(), &flange, 0.0f, FLANGE_HEIGHT, 0.0f, FLANGE_RADIUS,
                                              FLANGE_INNER_RADIUS);
        }
    }
    if (current_slot == STANDARD_SLOT) {
        Point const start_up = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
        Point const end_up = {.x = 1.0f, .y = 0.0f, .z = 0.0f};
        for (auto const side : {-1.0f, 1.0f}) {
            Point const from = {.x = side * 0.336f, .y = -0.05f, .z = end_height};
            Point const to = {.x = side * 0.032f, .y = -0.725f, .z = end_height};
            context->add_context_box_beam_with_up_vectors(context->output->tie_material(), &options, &from, &to, true, &start_up, false, &end_up, 0.062f,
                                                          0.078f, 0.0f);
        }
    }
    auto const at_last_step = context->step_index == context->step_count - 1 && context->second_requested;
    auto const plate_slot = at_last_step ? context->next_slot : context->previous_slot;
    if (current_slot != TRANSFER_SLOT || plate_slot != TRANSFER_SLOT) {
        return;
    }
    auto const plate_options = BoxBeamOption::noisy_texture | BoxBeamOption::start_cap | BoxBeamOption::end_cap;
    auto const plate_start = 0.015f + 0.0001f;
    auto const plate_end = plate_start - 0.015f;
    auto const start_height = at_last_step ? plate_start : -plate_start;
    auto const end_plate_height = at_last_step ? plate_end : -plate_end;
    for (auto const side : {1.0f, -1.0f}) {
        Point const from = {.x = side * 0.38f, .y = SPINE_OFFSET, .z = start_height};
        Point const to = {.x = side * 0.38f, .y = SPINE_OFFSET, .z = end_plate_height};
        context->add_context_box_beam(context->output->main_material(), &plate_options, &from, &to, 0.222f, 0.242f, 0.0f);
    }
}

void MackLaunchTrackStyle::build_transfer_diagonals(TrackMeshContext const* context, bool rising, Frame const* from_frame, Frame const* to_frame) const {
    auto const options = tie_beam_options(context->level);
    Frame center;
    engine::GraphTools::slerp_frames<float>(center, *from_frame, *to_frame, HALF);
    auto inverse = center;
    inverse.invert_rigid();
    auto* const builder = context->builder;
    builder->push_matrix();
    builder->set_matrix(center);
    auto const from_y = rising ? -0.58f : -0.08f;
    auto const to_y = rising ? -0.08f : -0.58f;
    Point const start_up = {.x = 0.0f, .y = 0.0f, .z = 1.0f};
    Point const end_up = {.x = 0.0f, .y = 0.0f, .z = -1.0f};
    for (auto const side : {-1.0f, 1.0f}) {
        auto const from = local_point(inverse, *from_frame, {.x = side * 0.38f, .y = from_y, .z = 0.0f});
        auto const to = local_point(inverse, *to_frame, {.x = side * 0.38f, .y = to_y, .z = 0.0f});
        context->add_context_box_beam_with_up_vectors(context->output->tie_material(), &options, &from, &to, true, &start_up, true, &end_up, 0.074f, 0.074f,
                                                      0.0f);
    }
    builder->pop_matrix();
}

void MackLaunchTrackStyle::build_lift_tie(TrackMeshContext const* context, float height) const {
    auto const options = tie_beam_options(context->level);
    auto const add_beam = [&](engine::RefObject* material, Point const& from, Point const& to, float width, float beam_height) {
        context->add_context_box_beam(material, &options, &from, &to, width, beam_height, 0.0f);
    };
    add_beam(context->output->tie_material(), {.x = -0.5f, .y = 0.0f, .z = height}, {.x = 0.5f, .y = 0.0f, .z = height}, 0.1f, 0.08f);
    add_beam(context->output->tie_material(), {.x = -0.34f, .y = 0.0f, .z = height}, {.x = -0.34f, .y = SPINE_OFFSET, .z = height}, 0.078f, 0.098f);
    add_beam(context->output->tie_material(), {.x = 0.34f, .y = 0.0f, .z = height}, {.x = 0.34f, .y = SPINE_OFFSET, .z = height}, 0.078f, 0.098f);
    add_beam(context->output->main_material(), {.x = -0.34f, .y = SPINE_OFFSET, .z = height}, {.x = 0.34f, .y = SPINE_OFFSET, .z = height}, 0.1f,
             0.08f);
}

void MackLaunchTrackStyle::build_lift_diagonals(TrackMeshContext const* context, Frame const* from_frame, Frame const* to_frame) const {
    auto const options = tie_beam_options(context->level);
    auto inverse = context->frame;
    inverse.invert_rigid();
    auto const local_from_frame = inverse * *from_frame;
    auto const local_to_frame = inverse * *to_frame;
    auto const add_diagonal = [&](Point const& from_point, Point const& to_point, Point const& start_up, Point const& end_up) {
        auto const from = transformed_point(local_from_frame, from_point);
        auto const to = transformed_point(local_to_frame, to_point);
        context->add_context_box_beam_with_up_vectors(context->output->tie_material(), &options, &from, &to, true, &start_up, true, &end_up, 0.068f, 0.068f,
                                                      0.0f);
    };
    Point const sideways_up = {.x = -1.0f, .y = 0.0f, .z = 0.0f};
    Point const downward_up = {.x = 0.0f, .y = -1.0f, .z = 0.0f};
    Point const backward_up = {.x = 0.0f, .y = 0.0f, .z = -1.0f};
    add_diagonal({.x = -0.34f, .y = SPINE_OFFSET, .z = -CAP_LIFT}, {.x = 0.34f, .y = SPINE_OFFSET, .z = CAP_LIFT}, sideways_up, sideways_up);
    add_diagonal({.x = -0.34f, .y = SPINE_OFFSET, .z = -CAP_LIFT}, {.x = -0.34f, .y = -0.06f, .z = 0.046f}, downward_up, backward_up);
    add_diagonal({.x = 0.34f, .y = SPINE_OFFSET, .z = -CAP_LIFT}, {.x = 0.34f, .y = -0.06f, .z = 0.046f}, downward_up, backward_up);
}

void MackLaunchTrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto const step_index = context->step_index;
    auto const step_count = context->step_count;
    auto const first_step_requested = step_index == 0 && context->first_requested;
    auto const last_step_requested = step_index == step_count - 1 && context->second_requested;
    auto const first_range_type = context->first_range_type;
    auto const second_range_type = context->second_range_type;
    auto const odd_step = (step_index & 1) != 0;
    auto const slot = context->current_slot;
    auto const options = tie_beam_options(context->level);
    auto const add_tie_beam = [&](Point const& from, Point const& to, float size) {
        context->add_context_box_beam(context->output->tie_material(), &options, &from, &to, size, size, 0.0f);
    };
    if (slot == LIFT_SLOT) {
        if (first_step_requested) {
            build_end_tie(context, false);
            build_lift_tie(context, -LIFT_END_SHIFT);
            return;
        }
        if (last_step_requested) {
            build_end_tie(context, true);
            build_lift_tie(context, LIFT_END_SHIFT);
            return;
        }
        if (!odd_step) {
            build_lift_tie(context, 0.0f);
            return;
        }
        auto from_frame = context->start_frame;
        auto to_frame = context->end_frame;
        if (step_index == 1) {
            from_frame.translate_locally(0.0f, 0.0f, -LIFT_END_SHIFT);
        }
        if (step_index == step_count - 2) {
            to_frame.translate_locally(0.0f, 0.0f, LIFT_END_SHIFT);
        }
        build_lift_diagonals(context, &from_frame, &to_frame);
        return;
    }
    if (slot == TRANSFER_SLOT) {
        if (has_flag(context->flags, CrossTieFlag::omits_branch_one_connectors)) {
            if (first_step_requested) {
                build_end_tie(context, false);
            } else if (last_step_requested) {
                build_end_tie(context, true);
            }
            return;
        }
        auto const range_shift = context->previous_slot == TRANSFER_SLOT ? 0.10000000149011612 : -0.10000000149011612;
        auto const rising = context->distance_into_range + range_shift < context->range_length * 0.5;
        if (odd_step) {
            build_transfer_diagonals(context, rising, &context->start_frame, &context->end_frame);
            return;
        }
        auto places_beams = step_index != 0 || first_range_type == TrackAttachmentType::none;
        if (step_index == step_count - 1) {
            if (second_range_type == TrackAttachmentType::transport_tie_gap) {
                auto to_frame = context->second_range_frame;
                to_frame.translate_locally(0.0f, 0.0f, -TRANSFER_TIE_SPACING);
                build_transfer_diagonals(context, rising, &context->frame, &to_frame);
            } else {
                places_beams = places_beams && second_range_type != TrackAttachmentType::brake_tie_gap;
            }
        }
        if (!places_beams) {
            return;
        }
        add_tie_beam({.x = -0.5f, .y = 0.0f, .z = 0.0f}, {.x = 0.5f, .y = 0.0f, .z = 0.0f}, 0.08f);
        add_tie_beam({.x = -0.38f, .y = 0.0f, .z = 0.0f}, {.x = -0.38f, .y = -0.63f, .z = 0.0f}, 0.078f);
        add_tie_beam({.x = 0.38f, .y = 0.0f, .z = 0.0f}, {.x = 0.38f, .y = -0.63f, .z = 0.0f}, 0.078f);
        add_tie_beam({.x = -0.38f, .y = SPINE_OFFSET, .z = 0.0f}, {.x = 0.38f, .y = SPINE_OFFSET, .z = 0.0f}, 0.08f);
        return;
    }
    if (slot != STANDARD_SLOT && slot != TWO_PIPE_SLOT && slot != TWO_PIPE_DIAGONAL_SLOT) {
        return;
    }
    if (first_step_requested) {
        build_end_tie(context, false);
        return;
    }
    if (last_step_requested) {
        build_end_tie(context, true);
        return;
    }
    if (odd_step) {
        if (slot == TWO_PIPE_SLOT) {
            return;
        }
        if (slot == TWO_PIPE_DIAGONAL_SLOT) {
            auto const is_tie_gap = [](TrackAttachmentType type) {
                return type == TrackAttachmentType::brake_tie_gap || type == TrackAttachmentType::transport_tie_gap;
            };
            if (step_index == 1 && (is_tie_gap(first_range_type) || context->frame_skewed || context->start_frame_skewed)) {
                return;
            }
            if (step_index == step_count - 2 && (is_tie_gap(second_range_type) || context->frame_skewed || context->end_frame_skewed)) {
                return;
            }
        }
        auto from_frame = context->start_frame;
        auto to_frame = context->end_frame;
        auto first_narrow = false;
        auto second_narrow = false;
        if (step_index == 1) {
            if (context->first_requested) {
                first_narrow = true;
                from_frame.translate_locally(0.0f, 0.0f, -CAP_LIFT);
            } else if (first_range_type != TrackAttachmentType::none) {
                from_frame = context->first_range_frame;
                if (first_range_type == TrackAttachmentType::brake_tie_gap) {
                    from_frame.translate_locally(0.0f, 0.0f, -0.5f);
                }
            }
        }
        if (step_index == step_count - 2) {
            if (context->second_requested) {
                second_narrow = true;
                to_frame.translate_locally(0.0f, 0.0f, CAP_LIFT);
            } else if (second_range_type != TrackAttachmentType::none) {
                to_frame = context->second_range_frame;
                if (second_range_type == TrackAttachmentType::brake_tie_gap) {
                    to_frame.translate_locally(0.0f, 0.0f, 0.5f);
                }
            }
        }
        auto const places_center_diagonal = step_index != 1 || first_range_type != TrackAttachmentType::brake_tie_gap;
        build_diagonal_tie_step(context, step_index < step_count / 2, first_narrow, second_narrow, &from_frame, &to_frame, places_center_diagonal,
                                slot == STANDARD_SLOT);
        return;
    }
    auto const blocked_by_first_range = step_index == 0 && first_range_type != TrackAttachmentType::none;
    auto const blocked_by_second_range = step_index == step_count - 1 && second_range_type != TrackAttachmentType::none;
    if (blocked_by_first_range || blocked_by_second_range) {
        return;
    }
    if (slot == STANDARD_SLOT) {
        Point const start_up = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
        Point const end_up = {.x = 1.0f, .y = 0.0f, .z = 0.0f};
        for (auto const side : {-1.0f, 1.0f}) {
            Point const from = {.x = side * 0.383f, .y = -0.035f, .z = 0.0f};
            Point const to = {.x = side * 0.025f, .y = -0.725f, .z = 0.0f};
            context->add_context_box_beam_with_up_vectors(context->output->tie_material(), &options, &from, &to, true, &start_up, false, &end_up, 0.078f,
                                                          0.078f, 0.0f);
        }
    }
    add_tie_beam({.x = -0.5f, .y = 0.0f, .z = 0.0f}, {.x = 0.5f, .y = 0.0f, .z = 0.0f}, 0.08f);
}

engine::Vector2<float> const* MackLaunchTrackStyle::rail_position(std::uint32_t index, std::int32_t slot) const {
    if (slot == TWO_PIPE_SLOT || slot == TWO_PIPE_DIAGONAL_SLOT) {
        return index <= 1 ? &rail_points[index] : nullptr;
    }
    if (slot == TRANSFER_SLOT || slot == LIFT_SLOT) {
        if (index <= 1) {
            return &rail_points[index];
        }
        return index <= 3 ? &rail_points[index + 1] : nullptr;
    }
    return index <= 2 ? &rail_points[index] : nullptr;
}

void MackLaunchTrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const {
    add_rail_lines(stack, slot, slot != TWO_PIPE_SLOT);
}

std::int32_t MackLaunchTrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    if (auto const* const special_track = segment->track()->special_track()) {
        if (special_track->as_transfer_table_special_track() != nullptr) {
            return TRANSFER_SLOT;
        }
        if (special_track->as_switch_track() != nullptr && requested != TWO_PIPE_SLOT && requested != TWO_PIPE_DIAGONAL_SLOT) {
            return TWO_PIPE_SLOT;
        }
    }
    if (segment->section->has_friction_tires()) {
        if (requested == TWO_PIPE_DIAGONAL_SLOT || requested == TRANSFER_SLOT) {
            return requested;
        }
        return TWO_PIPE_SLOT;
    }
    return requested >= TWO_PIPE_SLOT && requested <= LIFT_SLOT ? requested : STANDARD_SLOT;
}

void MackLaunchTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const* request) const {
    auto const slot = request->segment == nullptr ? STANDARD_SLOT : mapped_slot(request->segment);
    if (slot == TRANSFER_SLOT) {
        info->lists.add_module("spine_transfer");
    } else if (slot != TWO_PIPE_SLOT && slot != TWO_PIPE_DIAGONAL_SLOT) {
        info->lists.add_module("spine_standard");
    }
    apply_brake_consts(info, "mack_launch", FIRST_BRAKE_TYPE_NAME);
}

void MackLaunchTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "mack_launch", SECOND_BRAKE_TYPE_NAME);
}

void MackLaunchTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const* request) const {
    if (request->segment != nullptr && mapped_slot(request->segment) == TRANSFER_SLOT) {
        apply_transport_consts(info, "mack_launch", "transporta2");
        return;
    }
    apply_transport_consts(info, "mack_launch", "transporta1");
}

void MackLaunchTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "mack_launch", SECOND_TRANSPORT_TYPE_NAME);
}

void MackLaunchTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                  TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                  double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto const add_tube = [&](TubeFlag flags, TrackSegmentBuildContext const* tube_context, float lateral_offset, float vertical_offset) {
        lod_set.set().add_tube_lods(job_state, table, track, tube_context, &flags, piece_length, piece_start, piece_end, TUBE_RADIUS, lateral_offset,
                                    vertical_offset, 0.0, 0.0);
    };
    add_tube(TubeFlag::rail, context, -RAIL_OFFSET, 0.0f);
    add_tube(TubeFlag::mirrored_rail, context, RAIL_OFFSET, 0.0f);
    auto const current_slot = context->current_slot;
    auto const previous_slot = context->previous_slot;
    auto const next_slot = context->next_slot;
    if (current_slot == STANDARD_SLOT) {
        auto flags = TubeFlag::spine;
        if (previous_slot != STANDARD_SLOT) {
            flags = flags | TubeFlag::start_cap;
        }
        if (next_slot != STANDARD_SLOT) {
            flags = flags | TubeFlag::end_cap;
        }
        TrackSegmentBuildContext copy(*context);
        copy.end_extents.first_lateral = copy.end_extents.first_lateral + SPINE_EXTENT_GROWTH;
        copy.end_extents.second_lateral = copy.end_extents.second_lateral + SPINE_EXTENT_GROWTH;
        add_tube(flags, &copy, 0.0f, SPINE_OFFSET);
    } else if (current_slot == TRANSFER_SLOT) {
        TrackSegmentBuildContext copy(*context);
        copy.end_extents.first_lateral = previous_slot != TRANSFER_SLOT ? 0.2 : 0.01;
        copy.end_extents.second_lateral = next_slot != TRANSFER_SLOT ? 0.2 : 0.01;
        auto const add_beam = [&](double lateral_offset) {
            BoxSpineSettings settings{.start_cap = previous_slot != TRANSFER_SLOT, .end_cap = next_slot != TRANSFER_SLOT, .beveled_corners = true};
            lod_set.set().add_beam_box_spine_lods(job_state, table, track, &copy, &settings, BeamSpineShape::i_beam, piece_length, piece_start,
                                                  piece_end, 0.0, 0.22f, 0.24f, 0.015f, lateral_offset, SPINE_OFFSET);
        };
        add_beam(-0.38f);
        add_beam(0.38f);
    } else if (current_slot == LIFT_SLOT) {
        auto const step = piece_length * 1.5 / static_cast<double>(context->point_count);
        auto const spacing = step > 0.3 ? std::fmin(step, 1.3) : 0.3;
        auto const rings_per_repeat = std::max(engine::round_to_integer(3.0 / spacing), 1);
        auto const add_spine = [&](double lateral_offset) {
            BoxSpineSettings settings{.start_cap = previous_slot != LIFT_SLOT, .end_cap = next_slot != LIFT_SLOT};
            static_cast<FinalRenderSegment*>(lod_set.set().shared_object())
                ->add_box_spines(job_state, table, track, rings_per_repeat, context, &settings, piece_length, piece_start, piece_end, spacing, 0.1f,
                                 0.1f, lateral_offset, SPINE_OFFSET);
        };
        add_spine(-0.34f);
        add_spine(0.34f);
    }
    auto const weight = spine_weight(segment);
    auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
    auto const cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::level_two | CrossTieFlag::odd_step_count |
                                 CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;
    if (current_slot != TRANSFER_SLOT) {
        auto flags = cross_tie_flags;
        segment_object->add_cross_ties(job_state, table, track, const_cast<Segment*>(segment), context, &flags, nullptr, piece_length, piece_start,
                                       piece_end, static_cast<double>(weight * 0.5f), 0.0);
    } else {
        TrackSegmentBuildContext copy(*context);
        copy.end_extents.first_lateral = 0.3;
        copy.end_extents.second_lateral = 0.3;
        auto flags = cross_tie_flags;
        segment_object->add_cross_ties(job_state, table, track, const_cast<Segment*>(segment), &copy, &flags, nullptr, piece_length, piece_start,
                                       piece_end, static_cast<double>(TRANSFER_TIE_SPACING), 0.0);
        auto omitting_flags = cross_tie_flags | CrossTieFlag::omits_branch_one_connectors;
        segment_object->add_cross_ties(job_state, table, track, const_cast<Segment*>(segment), context, &omitting_flags, nullptr, piece_length,
                                       piece_start, piece_end, static_cast<double>(TRANSFER_TIE_SPACING), 0.0);
    }
    track->attach_lod_set(job_state, table, &lod_set.set());
}

MackLaunchTrackStyle::MackLaunchTrackStyle() : TrackStyle(TrackStyleId::mack_launch, 1.06) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("mack_launch/trackstyle.xml"));
    rail_points[0] = {.x = -0.53f, .y = 0.0f};
    rail_points[1] = {.x = 0.53f, .y = 0.0f};
    rail_points[2] = {.x = 0.0f, .y = -0.75f};
    rail_points[3] = {.x = 0.53f, .y = -0.75f};
    rail_points[4] = {.x = -0.53f, .y = -0.75f};
    core.cross_tie_open_end_margin = 0.0010000000474974513;
    core.piece_spacings[TRANSFER_SLOT] = 8.0;
    core.reset_spine_types();
    VersionNumber const spine_version = {.major_version = 2, .minor_version = 6, .revision = 8, .build = 2};
    spine_type = core.set_spine_type(STANDARD_SLOT, "Standard Track");
    spine_type->kind = RailConnectorPlacementType::mack_launch_tie_support_a;
    spine_type->weight = 1.04f;
    spine_type = core.set_spine_type(TWO_PIPE_SLOT, "2 Pipe Track");
    spine_type->kind = RailConnectorPlacementType::mack_launch_two_tube_tie_support;
    spine_type->weight = 1.04f;
    spine_type->minimum_version = spine_version;
    spine_type = core.set_spine_type(TWO_PIPE_DIAGONAL_SLOT, "2 Pipe Track (with Diagonals)");
    spine_type->kind = RailConnectorPlacementType::mack_launch_two_tube_tie_support;
    spine_type->weight = 1.04f;
    spine_type->minimum_version = spine_version;
    spine_type = core.set_spine_type(TRANSFER_SLOT, "Transfer Track");
    spine_type->weight = 1.34f;
    spine_type->minimum_version = spine_version;
    spine_type->allows_support_cross_ties = false;
    spine_type = core.set_spine_type(LIFT_SLOT, "Lift Track");
    spine_type->weight = 1.04f;
    spine_type->minimum_version = spine_version;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::mack_launch_tie_support_a, 0.1, 0.2, 0.0);
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::mack_launch_two_tube_tie_support, 0.1, 0.3, 0.0);
}
}
