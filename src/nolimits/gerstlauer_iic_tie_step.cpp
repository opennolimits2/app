#include "nolimits/gerstlauer_iic_track_style.hpp"

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/tie_frame_beam.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_styles.hpp"

namespace nolimits {

namespace {

using Point = engine::Vector3<float>;
using Frame = engine::Matrix4x3rm<float>;

constexpr BoxBeamOption bar_options = BoxBeamOption::noisy_texture;
constexpr float BAR_SIZE = 0.08f;
constexpr float EDGE_X = 0.5f;
constexpr float EDGE_Y = 0.02f;
constexpr float RAIL_RADIUS = 0.06f;
constexpr float CAP_TUBE_RADIUS = 0.04f;
constexpr float BEAM_SIZE = 0.05f;
constexpr float RANGE_PROBE_X = 0.19f;
constexpr float RANGE_PROBE_Y = 0.8f;
constexpr float CAP_INNER_X = 0.3f;
constexpr float CAP_INNER_Y = 0.12f;
constexpr float CAP_OUTER_X = 0.37f;
constexpr float FORK_X = 0.04f;
constexpr float FORK_Y = 0.8f;
constexpr float FORK_HEIGHT = 0.07f;
constexpr float FOURTH_FIRST_HEIGHT = -0.06f;
constexpr float EVEN_FIRST_HEIGHT = 0.01f;
constexpr float RANGE_TUBE_LOWERED = -0.08f;
constexpr float RANGE_TUBE_RAISED = 0.08f;
constexpr float FORK_LOWERED = -0.07f;
constexpr Point FORWARD_VECTOR = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
constexpr Point POSITIVE_X_VECTOR = {.x = 1.0f, .y = 0.0f, .z = 0.0f};
constexpr Point NEGATIVE_X_VECTOR = {.x = -1.0f, .y = 0.0f, .z = 0.0f};

}

void TrackMeshContext::add_gerstlauer_iic_range_tubes(Frame const& inverse, Frame const& range_frame, Point const& first_target,
                                                      Point const& second_target) const {
    auto const first_source = local_point(inverse, range_frame, {.x = -RANGE_PROBE_X, .y = RANGE_PROBE_Y, .z = 0.0f});
    auto const second_source = local_point(inverse, range_frame, {.x = RANGE_PROBE_X, .y = RANGE_PROBE_Y, .z = 0.0f});
    add_context_tube_without_up_vectors(output->tie_material(), &first_target, &first_source, CAP_TUBE_RADIUS);
    add_context_tube_without_up_vectors(output->tie_material(), &second_target, &second_source, CAP_TUBE_RADIUS);
}

void TrackMeshContext::add_gerstlauer_iic_up_beam(Point const& from, Point const& to) const {
    auto const beam_options = bar_options;
    add_context_box_beam_with_up_vectors(output->tie_material(), &beam_options, &from, &to, true, &POSITIVE_X_VECTOR, true, &NEGATIVE_X_VECTOR, BEAM_SIZE,
                                         BEAM_SIZE, 0.0f);
}

void TrackMeshContext::add_gerstlauer_iic_fork_tubes(Point const& first_from, Point const& first_to, Point const& second_from,
                                                     Point const& second_to) const {
    add_context_tube(output->tie_material(), &first_from, &first_to, false, &UPWARD_VECTOR, true, &FORWARD_VECTOR, CAP_TUBE_RADIUS);
    add_context_tube(output->tie_material(), &second_from, &second_to, false, &UPWARD_VECTOR, true, &FORWARD_VECTOR, CAP_TUBE_RADIUS);
}

void GerstlauerIICTrackStyle::build_tie_step(TrackMeshContext const* tie_context) const {
    auto* const context = const_cast<TrackMeshContext*>(tie_context);
    auto const third = context->at_piece_start;
    auto const fourth = context->at_piece_end;
    auto const open_start = context->open_start;
    auto const open_end = context->open_end;
    auto const value = context->previous_slot;
    auto const first_pair = context->current_slot;
    auto const second_pair = context->next_slot;
    auto odd = false;
    if (!third && !fourth) {
        odd = (context->step_index & 1) != 0;
    }
    auto const start_bolts = third && !open_start ? value == first_pair : false;
    auto const end_bolts = fourth && !open_end && second_pair == first_pair;
    if (first_pair == 1) {
        if (third) {
            place_with_bolts(context, "tie_start_best.lwo", start_bolts);
            return;
        }
        if (fourth) {
            place_with_bolts(context, "tie_end_best.lwo", end_bolts);
            return;
        }
        auto const options = bar_options;
        Point const from = {.x = -EDGE_X, .y = EDGE_Y, .z = 0.0f};
        Point const to = {.x = EDGE_X, .y = EDGE_Y, .z = 0.0f};
        context->add_context_box_beam(context->output->tie_material(), &options, &from, &to, BAR_SIZE, BAR_SIZE, 0.0f);
        return;
    }
    auto matrix = context->frame;
    auto inverse = context->frame;
    matrix.invert_affine_into(inverse);
    auto first_height = 0.0f;
    auto second_height = 0.0f;
    if (third) {
        place_with_bolts(context, "starttie.lwo", start_bolts);
        if (context->at_first_step && context->at_last_step && context->second_range_type == TrackAttachmentType::rail_connector_tie_gap) {
            context->add_gerstlauer_iic_range_tubes(inverse, context->second_range_frame, {.x = -CAP_INNER_X, .y = CAP_INNER_Y, .z = RANGE_TUBE_LOWERED},
                            {.x = CAP_INNER_X, .y = CAP_INNER_Y, .z = RANGE_TUBE_LOWERED});
        }
    } else if (fourth) {
        place_with_bolts(context, "endtie.lwo", end_bolts);
        if (context->at_last_step && context->at_first_step && context->first_range_type == TrackAttachmentType::rail_connector_tie_gap) {
            context->add_gerstlauer_iic_range_tubes(inverse, context->first_range_frame, {.x = -CAP_INNER_X, .y = CAP_INNER_Y, .z = RANGE_TUBE_RAISED},
                            {.x = CAP_INNER_X, .y = CAP_INNER_Y, .z = RANGE_TUBE_RAISED});
        }
        first_height = FOURTH_FIRST_HEIGHT;
        second_height = 0.14f;
    } else if (odd) {
        auto const options = bar_options;
        Point const from = {.x = -EDGE_X, .y = EDGE_Y, .z = 0.0f};
        Point const to = {.x = EDGE_X, .y = EDGE_Y, .z = 0.0f};
        context->add_context_box_beam(context->output->tie_material(), &options, &from, &to, BAR_SIZE, BAR_SIZE, 0.0f);
        first_height = FOURTH_FIRST_HEIGHT;
        second_height = -0.01f;
    } else {
        Point const from = {.x = -EDGE_X, .y = 0.0f, .z = 0.0f};
        Point const to = {.x = EDGE_X, .y = 0.0f, .z = 0.0f};
        context->add_context_tube_without_up_vectors(context->output->tie_material(), &from, &to, RAIL_RADIUS);
        if (context->at_last_step && context->second_range_type == TrackAttachmentType::rail_connector_tie_gap) {
            context->add_gerstlauer_iic_range_tubes(inverse, context->second_range_frame, {.x = -CAP_OUTER_X, .y = 0.0f, .z = 0.0f},
                            {.x = CAP_OUTER_X, .y = 0.0f, .z = 0.0f});
        }
        first_height = EVEN_FIRST_HEIGHT;
        second_height = RAIL_RADIUS;
        if (context->at_first_step && context->first_range_type == TrackAttachmentType::rail_connector_tie_gap) {
            context->add_gerstlauer_iic_range_tubes(inverse, context->first_range_frame, {.x = -CAP_OUTER_X, .y = 0.0f, .z = 0.0f},
                            {.x = CAP_OUTER_X, .y = 0.0f, .z = 0.0f});
            first_height = EVEN_FIRST_HEIGHT;
            second_height = RAIL_RADIUS;
        }
    }
    if (!third) {
        Frame const* start_side = &context->start_frame;
        auto start_height = first_height;
        if (context->at_first_step && context->first_range_type == TrackAttachmentType::rail_connector_tie_gap) {
            start_side = &context->first_range_frame;
        } else if (context->step_index == 1) {
            start_height = -0.16f;
        }
        auto const from = local_point(inverse, *start_side, {.x = -EDGE_X, .y = EDGE_Y, .z = start_height});
        Point const to = {.x = EDGE_X, .y = EDGE_Y, .z = second_height};
        context->add_gerstlauer_iic_up_beam(from, to);
    }
    if (context->at_last_step && context->second_range_type == TrackAttachmentType::rail_connector_tie_gap) {
        Point const from = {.x = -EDGE_X, .y = EDGE_Y, .z = -second_height};
        auto const to = local_point(inverse, context->second_range_frame, {.x = EDGE_X, .y = EDGE_Y, .z = -first_height});
        context->add_gerstlauer_iic_up_beam(from, to);
    }
    if (!odd) {
        return;
    }
    {
        Frame const* start_side = &context->start_frame;
        auto lowered = false;
        if (context->at_first_step && context->first_range_type == TrackAttachmentType::rail_connector_tie_gap) {
            start_side = &context->first_range_frame;
        } else if (context->step_index == 1 && context->first_range_type == TrackAttachmentType::none) {
            lowered = true;
        }
        Point const first_probe = lowered ? Point{.x = -CAP_INNER_X, .y = CAP_INNER_Y, .z = RANGE_TUBE_LOWERED}
                                          : Point{.x = -CAP_OUTER_X, .y = 0.0f, .z = 0.0f};
        Point const second_probe = lowered ? Point{.x = CAP_INNER_X, .y = CAP_INNER_Y, .z = RANGE_TUBE_LOWERED}
                                           : Point{.x = CAP_OUTER_X, .y = 0.0f, .z = 0.0f};
        auto const first_from = local_point(inverse, *start_side, first_probe);
        auto const second_from = local_point(inverse, *start_side, second_probe);
        context->add_gerstlauer_iic_fork_tubes(first_from, {.x = -FORK_X, .y = FORK_Y, .z = FORK_HEIGHT}, second_from,
                       {.x = FORK_X, .y = FORK_Y, .z = FORK_HEIGHT});
    }
    {
        Frame const* end_side = &context->end_frame;
        auto raised = false;
        if (context->at_last_step && context->second_range_type == TrackAttachmentType::rail_connector_tie_gap) {
            end_side = &context->second_range_frame;
        } else if (context->step_index == context->step_count - 2 && context->second_range_type == TrackAttachmentType::none) {
            raised = true;
        }
        Point const first_probe = raised ? Point{.x = -CAP_INNER_X, .y = CAP_INNER_Y, .z = RANGE_TUBE_RAISED}
                                         : Point{.x = -CAP_OUTER_X, .y = 0.0f, .z = 0.0f};
        Point const second_probe = raised ? Point{.x = CAP_INNER_X, .y = CAP_INNER_Y, .z = RANGE_TUBE_RAISED}
                                          : Point{.x = CAP_OUTER_X, .y = 0.0f, .z = 0.0f};
        auto const first_from = local_point(inverse, *end_side, first_probe);
        auto const second_from = local_point(inverse, *end_side, second_probe);
        context->add_gerstlauer_iic_fork_tubes(first_from, {.x = -FORK_X, .y = FORK_Y, .z = FORK_LOWERED}, second_from,
                       {.x = FORK_X, .y = FORK_Y, .z = FORK_LOWERED});
    }
}

}
