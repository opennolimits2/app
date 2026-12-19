#include "nolimits/maurer_x_train_track_style.hpp"

#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_styles.hpp"

#include <cstdint>

namespace nolimits {

namespace {

using Point = engine::Vector3<float>;
using Frame = engine::Matrix4x3rm<float>;

constexpr float PIPE_HALF_LENGTH = 0.6f;
constexpr float BOLT_X = 0.485f;
constexpr float BOLT_Y = 0.035f;
constexpr float BOLT_Z = 0.18f;
constexpr float BOLT_SPREAD = 0.026f;
constexpr float FLANGE_Y = -0.6f;
constexpr float FLANGE_RADIUS = 0.46f;
constexpr float FLANGE_INNER_RADIUS = 0.39f;
constexpr std::int32_t FLANGE_COUNT = 0x1e;
constexpr Point FIRST_UP_VECTOR = {.x = -1.0f, .y = 0.0f, .z = 0.0f};
constexpr Point SECOND_UP_VECTOR = {.x = 1.0f, .y = 0.0f, .z = 0.0f};

BoltFlangeParameters flange_parameters() {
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

}

namespace {

void place_end_bolts(TrackMeshContext* context) {
    context->place(0, -BOLT_X, BOLT_Y, BOLT_Z, BOLT_SPREAD);
    context->place(0, -BOLT_X, -BOLT_Y, BOLT_Z, BOLT_SPREAD);
    context->place(0, BOLT_X, BOLT_Y, BOLT_Z, BOLT_SPREAD);
    context->place(0, BOLT_X, -BOLT_Y, BOLT_Z, BOLT_SPREAD);
}

}

void TrackMeshContext::place_maurer_x_train_start_nuts() {
    place_rotated_half_turn(1, -BOLT_X, BOLT_Y, BOLT_Z, BOLT_SPREAD);
    place_rotated_half_turn(1, -BOLT_X, -BOLT_Y, BOLT_Z, BOLT_SPREAD);
    place_rotated_half_turn(1, BOLT_X, BOLT_Y, BOLT_Z, BOLT_SPREAD);
    place_rotated_half_turn(1, BOLT_X, -BOLT_Y, BOLT_Z, BOLT_SPREAD);
}

void TrackMeshContext::place_maurer_x_train_flange(bool nut) {
    auto* const material = output->main_material();
    auto const parameters = flange_parameters();
    if (nut) {
        place_nut_flange(FLANGE_COUNT, material, &parameters, 0.0f, FLANGE_Y, 0.0f, FLANGE_RADIUS, FLANGE_INNER_RADIUS);
        return;
    }
    place_bolt_flange(FLANGE_COUNT, material, &parameters, 0.0f, FLANGE_Y, 0.0f, FLANGE_RADIUS, FLANGE_INNER_RADIUS);
}

void MaurerXTrainTrackStyle::build_tie_step(TrackMeshContext const* tie_context) const {
    auto* const context = const_cast<TrackMeshContext*>(tie_context);
    auto const third = context->at_piece_start;
    auto const fourth = context->at_piece_end;
    auto const is_open_start = context->open_start;
    auto const is_open_end = context->open_end;
    auto const step_index = context->step_index;
    auto const second_at_end = context->second_requested && step_index == context->step_count - 2;
    auto const first_at_start = context->first_requested && step_index == 1;
    auto const value = context->previous_slot;
    auto const first_pair = context->current_slot;
    auto const second_pair = context->next_slot;
    auto* const top = context->builder->top_matrix();
    auto inverse = Frame::identity();
    if (top != nullptr) {
        inverse = *top;
        inverse.invert_rigid();
    }
    auto const finish = [&] {
        if (fourth && !is_open_end) {
            place_end_bolts(context);
        }
    };
    if (static_cast<std::uint32_t>(first_pair - 1) <= 1) {
        if ((step_index & 1) != 0) {
            if (first_pair == 1) {
                Point const first_probe = {.x = -PIPE_HALF_LENGTH, .y = 0.0f, .z = first_at_start ? -0.3f : -0.13f};
                auto const from = transformed_point(inverse, transformed_point(context->start_frame, first_probe));
                Point const second_probe = {.x = PIPE_HALF_LENGTH, .y = 0.0f, .z = second_at_end ? 0.3f : 0.13f};
                auto const to = transformed_point(inverse, transformed_point(context->end_frame, second_probe));
                context->add_context_tube(context->output->tie_material(), &from, &to, true, &FIRST_UP_VECTOR, true, &SECOND_UP_VECTOR, 0.06f);
            }
            if (third && !is_open_start) {
                context->place_maurer_x_train_start_nuts();
            }
            finish();
            return;
        }
        if (third) {
            {
                ModelPlacementParameters const parameters;
                place_level_model(context, "xtrain_2pipetie_start_best.3DS", "xtrain_2pipetie_start_good.3DS",
                                  "xtrain_2pipetie_start_normal.3DS", parameters);
            }
            if (!is_open_start) {
                context->place_maurer_x_train_start_nuts();
            }
            finish();
            return;
        }
        if (fourth) {
            {
                ModelPlacementParameters const parameters;
                place_level_model(context, "xtrain_2pipetie_end_best.3DS", "xtrain_2pipetie_end_good.3DS", "xtrain_2pipetie_end_normal.3DS",
                                  parameters);
            }
            finish();
            return;
        }
        Point const from = {.x = PIPE_HALF_LENGTH, .y = 0.0f, .z = 0.0f};
        Point const to = {.x = -PIPE_HALF_LENGTH, .y = 0.0f, .z = 0.0f};
        context->add_context_tube_without_up_vectors(context->output->tie_material(), &from, &to, 0.07f);
        return;
    }
    if (third) {
        if (!is_open_start) {
            {
                ModelPlacementParameters parameters;
                parameters.places_bolts = true;
                place_level_model(context, "xtrain_2pipetie_start_best.3DS", "xtrain_2pipetie_start_good.3DS",
                                  "xtrain_2pipetie_start_normal.3DS", parameters);
                if ((context->level == TrackMeshLevel::highest || context->level == TrackMeshLevel::high) && value == 0) {
                    context->place_maurer_x_train_flange(true);
                }
            }
            context->place_maurer_x_train_start_nuts();
        }
    } else if (fourth) {
        if (!is_open_end) {
            ModelPlacementParameters parameters;
            parameters.places_bolts = true;
            place_level_model(context, "xtrain_2pipetie_end_best.3DS", "xtrain_2pipetie_end_good.3DS", "xtrain_2pipetie_end_normal.3DS",
                              parameters);
            if ((context->level == TrackMeshLevel::highest || context->level == TrackMeshLevel::high) && second_pair == 0) {
                context->place_maurer_x_train_flange(false);
            }
        }
    } else {
        ModelPlacementParameters const parameters;
        place_level_model(context, "xtrain_vtie_best.3DS", "xtrain_vtie_good.3DS", "xtrain_vtie_normal.3DS", parameters);
        return;
    }
    finish();
}

}
