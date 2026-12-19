#include "nolimits/zierer_tower1200_track_style.hpp"

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/tie_frame_beam.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/zierer_tie_beams.hpp"

#include <cstdint>

namespace nolimits {

namespace {

using Point = engine::Vector3<float>;

constexpr float TUBE_RADIUS = 0.03805f;
constexpr float FLANGE_Y = -1.04f;
constexpr float FLANGE_RADIUS = 0.14f;
constexpr float FLANGE_INNER_RADIUS = 0.0854f;
constexpr std::int32_t FLANGE_BOLT_COUNT = 7;
constexpr float MIDDLE_BEAM_SIZE = 0.1f;
constexpr float SIDE_BEAM_SIZE = 0.09f;

}

void TrackMeshContext::add_zierer_tower_wide_odd_step() const {
    auto const inverse = inverted_frame();
    auto const second_to_last_step = step_index == step_count - 2;
    add_zierer_tube(inverse, start_frame, frame_point(0.48f, 0.0f, 0.0f), end_frame, frame_point(-0.48f, 0.0f, 0.0f), UPWARD_VECTOR, DOWNWARD_VECTOR,
                    TUBE_RADIUS);
    if (second_to_last_step && second_range_type == TrackAttachmentType::none) {
        add_zierer_tube(inverse, start_frame, frame_point(-0.425f, -0.1f, -0.0f), end_frame, frame_point(-0.02f, -1.04f, 0.08f), UPWARD_VECTOR,
                        BACKWARD_VECTOR, TUBE_RADIUS);
        add_zierer_tube(inverse, start_frame, frame_point(0.425f, -0.1f, -0.0f), end_frame, frame_point(0.02f, -1.04f, 0.08f), UPWARD_VECTOR,
                        BACKWARD_VECTOR, TUBE_RADIUS);
        return;
    }
    add_zierer_tube(inverse, end_frame, frame_point(-0.425f, -0.1f, 0.0f), start_frame, frame_point(-0.02f, -1.04f, -0.08f), DOWNWARD_VECTOR,
                    BACKWARD_VECTOR, TUBE_RADIUS);
    add_zierer_tube(inverse, end_frame, frame_point(0.425f, -0.1f, 0.0f), start_frame, frame_point(0.02f, -1.04f, -0.08f), DOWNWARD_VECTOR,
                    BACKWARD_VECTOR, TUBE_RADIUS);
}

void ZiererTower1200TrackStyle::build_tie_step(TrackMeshContext const* tie_context) const {
    auto* const context = const_cast<TrackMeshContext*>(tie_context);
    auto const third = context->at_piece_start;
    auto const fourth = context->at_piece_end;
    auto const start_flag = third && !context->open_start;
    auto const end_flag = fourth && !context->open_end;
    auto const odd_step = !(third || fourth) && (context->step_index & 1) != 0;
    auto const current_slot = context->current_slot;
    auto const options = zierer_tie_options(context->level);
    auto const flange_parameters = [](bool places_bolts) -> BoltFlangeParameters {
        return {.start_angle = 0.0f,
                .bolt_size = 0.0f,
                .diameter_override = 0.1f,
                .reversed = false,
                .adds_wedge_heads = true,
                .places_bolts = places_bolts,
                .skips_plate = false,
                .sinks_into_tube = false,
                .low_render_layer = false,
                .overrides_diameter = false};
    };
    if (static_cast<std::uint32_t>(current_slot) > 1) {
        auto const bolts_on_end = end_flag && current_slot == 2 && context->next_slot == 2;
        auto const nuts_on_start = start_flag && current_slot == 2 && context->previous_slot == 2;
        if (third) {
            auto const parameters = flange_parameters(start_flag);
            place_zierer_tie_model(context, start_flag, "tc1200/tie1200_start_best.lwo", "tc1200/tie1200_start_norm.lwo");
            context->add_zierer_tower_wide_tie_beams(options);
            if (nuts_on_start) {
                auto* const material = context->output->main_material();
                context->place_nut_flange(FLANGE_BOLT_COUNT, material, &parameters, 0.0f, FLANGE_Y, 0.0f, FLANGE_RADIUS, FLANGE_INNER_RADIUS);
            }
        } else if (fourth) {
            auto const parameters = flange_parameters(end_flag);
            place_zierer_tie_model(context, end_flag, "tc1200/tie1200_end_best.lwo", "tc1200/tie1200_end_norm.lwo");
            context->add_zierer_tower_wide_tie_beams(options);
            if (bolts_on_end) {
                auto* const material = context->output->main_material();
                context->place_bolt_flange(FLANGE_BOLT_COUNT, material, &parameters, 0.0f, FLANGE_Y, 0.0f, FLANGE_RADIUS, FLANGE_INNER_RADIUS);
            }
        } else if (odd_step) {
            context->add_zierer_tower_wide_odd_step();
            return;
        } else {
            context->add_zierer_box(options, frame_point(0.6f, 0.0f, 0.0f), frame_point(-0.6f, 0.0f, 0.0f), MIDDLE_BEAM_SIZE, MIDDLE_BEAM_SIZE);
            context->add_zierer_box(options, frame_point(0.47f, 0.0f, 0.0f), frame_point(0.0f, -1.04f, 0.0f), SIDE_BEAM_SIZE, SIDE_BEAM_SIZE);
            context->add_zierer_box(options, frame_point(-0.47f, 0.0f, 0.0f), frame_point(0.0f, -1.04f, 0.0f), SIDE_BEAM_SIZE, SIDE_BEAM_SIZE);
        }
        if (context->at_first_step && context->first_range_type == TrackAttachmentType::rail_connector_tie_gap) {
            auto const inverse = context->inverted_frame();
            context->add_zierer_tube(inverse, context->first_range_frame, frame_point(0.54f, 0.0f, 0.0f), context->frame, frame_point(-0.48f, 0.0f, 0.0f),
                                     UPWARD_VECTOR, DOWNWARD_VECTOR, TUBE_RADIUS);
            context->add_zierer_tube(inverse, context->first_range_frame, frame_point(-0.43f, -0.05f, -0.06f), context->frame,
                                     frame_point(-0.03f, -1.0f, 0.1f), UPWARD_VECTOR, BACKWARD_VECTOR, TUBE_RADIUS);
            context->add_zierer_tube(inverse, context->first_range_frame, frame_point(0.43f, -0.05f, -0.06f), context->frame,
                                     frame_point(0.03f, -1.0f, 0.1f), UPWARD_VECTOR, BACKWARD_VECTOR, TUBE_RADIUS);
        }
        if (context->at_last_step && context->second_range_type == TrackAttachmentType::rail_connector_tie_gap) {
            auto const inverse = context->inverted_frame();
            context->add_zierer_tube(inverse, context->frame, frame_point(0.48f, 0.0f, 0.0f), context->second_range_frame, frame_point(-0.54f, 0.0f, 0.0f),
                                     UPWARD_VECTOR, DOWNWARD_VECTOR, TUBE_RADIUS);
            context->add_zierer_tube(inverse, context->second_range_frame, frame_point(-0.43f, -0.05f, 0.06f), context->frame,
                                     frame_point(-0.03f, -1.0f, -0.1f), UPWARD_VECTOR, BACKWARD_VECTOR, TUBE_RADIUS);
            context->add_zierer_tube(inverse, context->second_range_frame, frame_point(0.43f, -0.05f, 0.06f), context->frame,
                                     frame_point(0.03f, -1.0f, -0.1f), UPWARD_VECTOR, BACKWARD_VECTOR, TUBE_RADIUS);
        }
        return;
    }
    if (current_slot == 0) {
        if (odd_step) {
            auto const inverse = context->inverted_frame();
            context->add_zierer_tube(inverse, context->start_frame, frame_point(0.45f, -0.0f, -0.02f), context->end_frame,
                                     frame_point(-0.45f, -0.0f, 0.02f), UPWARD_VECTOR, DOWNWARD_VECTOR, TUBE_RADIUS);
            return;
        }
        if (context->at_first_step && context->first_range_type == TrackAttachmentType::rail_connector_tie_gap) {
            auto const inverse = context->inverted_frame();
            context->add_zierer_tube(inverse, context->first_range_frame, frame_point(0.48f, -0.0f, -0.02f), context->frame,
                                     frame_point(-0.45f, -0.0f, 0.02f), UPWARD_VECTOR, DOWNWARD_VECTOR, TUBE_RADIUS);
        }
        if (context->at_last_step && context->second_range_type == TrackAttachmentType::rail_connector_tie_gap) {
            auto const inverse = context->inverted_frame();
            context->add_zierer_tube(inverse, context->frame, frame_point(0.45f, -0.0f, -0.02f), context->second_range_frame,
                                     frame_point(-0.48f, -0.0f, 0.02f), UPWARD_VECTOR, DOWNWARD_VECTOR, TUBE_RADIUS);
        }
    }
    if (odd_step) {
        return;
    }
    if (third) {
        place_zierer_tie_model(context, start_flag, "tc1200/tie1200_start_best.lwo", "tc1200/tie1200_start_norm.lwo");
        return;
    }
    if (fourth) {
        place_zierer_tie_model(context, end_flag, "tc1200/tie1200_end_best.lwo", "tc1200/tie1200_end_norm.lwo");
        return;
    }
    context->add_zierer_box(options, frame_point(0.6f, 0.0f, 0.0f), frame_point(-0.6f, 0.0f, 0.0f), MIDDLE_BEAM_SIZE, MIDDLE_BEAM_SIZE);
}

}
