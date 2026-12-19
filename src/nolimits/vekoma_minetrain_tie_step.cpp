#include "nolimits/vekoma_minetrain_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/material_cache.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_style.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace nolimits {

namespace {

using Point = engine::Vector3<float>;
using Frame = engine::Matrix4x3rm<float>;

constexpr std::size_t MATERIAL_REFERENCE = 2;

constexpr double SHORT_STEP_BOUND_FIRST = 0.2f;
constexpr float BAR_X = 0.44f;
constexpr float PROFILE_WIDTH = 0.04f;
constexpr float PROFILE_THICKNESS = 0.004f;
constexpr float BOLT_DEPTH_LOWER = -0.02f;
constexpr float BOLT_DEPTH_UPPER = 0.02f;
constexpr float BOLT_SPREAD = 0.013f;
constexpr float CENTRE_BOLT_LOWER = -0.05f;
constexpr float CENTRE_BOLT_UPPER = 0.05f;
constexpr float CENTRE_BEAM_REACH = 0.68f;
constexpr float CENTRE_BEAM_LIFT = 0.07f;
constexpr float CENTRE_BEAM_HEIGHT = 0.1f;
constexpr BoxBeamOption capped_beam_options =
    BoxBeamOption::noisy_texture | BoxBeamOption::start_cap | BoxBeamOption::end_cap | BoxBeamOption::alternative_texture_axis;
constexpr BoxBeamOption side_beam_options = BoxBeamOption::noisy_texture | BoxBeamOption::alternative_texture_axis;
constexpr ProfileBeamOption level_zero_profile_options = ProfileBeamOption::noisy_texture | ProfileBeamOption::start_cap | ProfileBeamOption::end_cap;
constexpr float END_BEAM_X = 0.68f;
constexpr float END_BEAM_DEPTH = 0.08375f;
constexpr float END_BEAM_WIDTH = 0.0525f;
constexpr float SIDE_BEAM_WIDTH = 0.1f;
constexpr float SIDE_BEAM_HEIGHT = 0.07f;
constexpr float SIDE_BEAM_Y = 0.645f;
constexpr float SIDE_BEAM_HALF_LENGTH = 0.0575f;
constexpr float END_BOLT_X = 0.645f;
constexpr float END_BOLT_HEIGHT = 0.11f;
constexpr std::int32_t FLANGE_COUNT = 12;
constexpr float FLANGE_Y = -0.51f;
constexpr float FLANGE_HEIGHT = 0.3f;
constexpr float FLANGE_RADIUS = 0.22f;
constexpr float FLANGE_INNER_RADIUS = 0.17f;
constexpr Point RAIL_DIRECTION = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
constexpr Point UPWARD_DIRECTION = {.x = 0.0f, .y = 0.0f, .z = 1.0f};
constexpr Point DOWNWARD_DIRECTION = {.x = 0.0f, .y = 0.0f, .z = -1.0f};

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

float adjusted_height(float height) {
    return static_cast<float>((static_cast<double>(height) + 0.02f) - 0.004f);
}

}

void TrackMeshContext::place_minetrain_flange(bool nut, float height) {
    auto* const material = output->main_material();
    auto const parameters = flange_parameters();
    if (nut) {
        place_nut_flange(FLANGE_COUNT, material, &parameters, 0.0f, FLANGE_Y, height, FLANGE_RADIUS, FLANGE_INNER_RADIUS);
        return;
    }
    place_bolt_flange(FLANGE_COUNT, material, &parameters, 0.0f, FLANGE_Y, height, FLANGE_RADIUS, FLANGE_INNER_RADIUS);
}

void TrackMeshContext::place_minetrain_rail_bolt(Point const& point, float depth) {
    place_oriented(&RAIL_DIRECTION, 1, point.x, adjusted_height(point.y), point.z + depth, BOLT_SPREAD);
}

engine::RefObject* TrackMeshOutput::minetrain_tie_material() {
    if (references[MATERIAL_REFERENCE] != nullptr) {
        return references[MATERIAL_REFERENCE].get();
    }
    std::uint16_t const flags = 0;
    references[MATERIAL_REFERENCE] = render_style->cached_named_material("AUTOTIEMINETRAIN", &flags);
    return references[MATERIAL_REFERENCE].get();
}

void VekomaMinetrainTrackStyle::build_tie_step(TrackMeshContext const* tie_context) const {
    auto* const context = const_cast<TrackMeshContext*>(tie_context);
    auto const value = context->previous_slot;
    auto const first_pair = context->current_slot;
    auto const second_pair = context->next_slot;
    auto const first_pair_plain = (first_pair & ~2) == 0;
    auto const first_pair_marked = (first_pair & ~1) == 2;
    auto const value_marked = (value & ~1) == 2;
    auto const second_pair_marked = (second_pair & ~1) == 2;
    auto* const typed_options = dynamic_cast<VekomaMinetrainTrackStyle::TieUserObj*>(context->options);
    auto const places_tie_models = typed_options == nullptr || typed_options->places_tie_models;
    auto const places_cross_beams = typed_options == nullptr || typed_options->places_cross_beams;
    auto const base_height = first_pair_marked ? -0.37f : -0.315f;
    auto const finish = [&] {
        if (typed_options != nullptr) {
            typed_options->step_counter = typed_options->step_counter + 1;
        }
    };
    auto const first_range_type = context->first_range_type;
    auto const second_range_type = context->second_range_type;
    if (first_range_type != TrackAttachmentType::none) {
        if (second_range_type == TrackAttachmentType::none && context->step_count == 2 && context->step_index == 0 && context->step_length < SHORT_STEP_BOUND_FIRST) {
            return;
        }
    } else if (second_range_type != TrackAttachmentType::none && context->step_count == 2 && context->step_index == 1 && context->step_length < SHORT_STEP_BOUND_FIRST) {
        return;
    }
    auto stop = false;
    auto ready = false;
    if (context->at_piece_start) {
        if (typed_options != nullptr) {
            typed_options->step_counter = 0;
        }
        stop = true;
        if (first_pair_marked) {
            if (places_tie_models) {
                {
                    ModelPlacementParameters parameters;
                    parameters.places_bolts = value_marked;
                    place_path(context, "minetrain_tie_cbeam_start.lwo", parameters);
                }
                if (!value_marked && value != -1) {
                    ModelPlacementParameters parameters;
                    place_path(context, "minetrain_tie_cbeam_adapter.lwo", parameters);
                    context->place_minetrain_flange(true, -FLANGE_HEIGHT);
                    context->place_minetrain_flange(false, FLANGE_HEIGHT);
                }
            }
        } else if (!context->open_start && !value_marked) {
            if (places_tie_models) {
                context->place_minetrain_flange(true, 0.0f);
            }
            ready = context->step_count > 1;
            stop = !(ready && first_pair_plain && places_cross_beams);
        }
    } else if (context->at_piece_end) {
        stop = true;
        if (first_pair_marked) {
            ready = second_pair_marked;
            if (places_tie_models) {
                {
                    ModelPlacementParameters parameters;
                    parameters.places_bolts = second_pair_marked;
                    parameters.first_bolt_option = true;
                    parameters.rotated_half_turn = true;
                    place_path(context, "minetrain_tie_cbeam_start.lwo", parameters);
                }
                ready = false;
                if (!second_pair_marked && second_pair != -1) {
                    ModelPlacementParameters parameters;
                    parameters.rotated_half_turn = true;
                    place_path(context, "minetrain_tie_cbeam_adapter.lwo", parameters);
                    context->place_minetrain_flange(true, FLANGE_HEIGHT);
                    context->place_minetrain_flange(false, -FLANGE_HEIGHT);
                }
            }
            stop = !(ready && first_pair_plain && places_cross_beams);
        } else if (!context->open_end && !second_pair_marked) {
            if (places_tie_models) {
                context->place_minetrain_flange(false, 0.0f);
            }
            ready = context->step_count > 1;
            stop = !(ready && first_pair_plain && places_cross_beams);
        }
    } else {
        ready = true;
        auto places_models = false;
        if (typed_options != nullptr) {
            auto const counter = typed_options->step_counter;
            if ((counter & 1) != 0) {
                places_models = true;
            } else if (second_range_type == TrackAttachmentType::none && context->step_index + 2 >= context->step_count) {
                typed_options->step_counter = counter + 1;
                places_models = true;
            }
        }
        if (places_models) {
            ready = false;
            if (places_tie_models) {
                ModelPlacementParameters const parameters;
                auto const level = context->level;
                if (first_pair_marked) {
                    place_path(context, level == TrackMeshLevel::highest ? "minetrain_tie_cbeam_best.lwo" : "minetrain_tie_cbeam_good.lwo", parameters);
                } else if (level == TrackMeshLevel::high) {
                    place_path(context, "minetrain_tie_good.lwo", parameters);
                } else if (level != TrackMeshLevel::highest) {
                    place_path(context, "minetrain_tie_norm.lwo", parameters);
                } else {
                    place_path(context, "minetrain_tie_best.lwo", parameters);
                }
            }
            if (first_pair_plain && places_cross_beams) {
                auto const end_height = (base_height + 0.05f) + 0.005f;
                auto const first_end_beam_options = capped_beam_options;
                Point const first_from = {.x = -END_BEAM_X, .y = end_height, .z = -END_BEAM_DEPTH};
                Point const first_to = {.x = END_BEAM_X, .y = end_height, .z = -END_BEAM_DEPTH};
                context->add_context_box_beam(context->output->minetrain_tie_material(), &first_end_beam_options, &first_from, &first_to, END_BEAM_WIDTH,
                                     CENTRE_BEAM_HEIGHT, 0.0f);
                auto const second_end_beam_options = capped_beam_options;
                Point const second_from = {.x = -END_BEAM_X, .y = end_height, .z = END_BEAM_DEPTH};
                Point const second_to = {.x = END_BEAM_X, .y = end_height, .z = END_BEAM_DEPTH};
                context->add_context_box_beam(context->output->minetrain_tie_material(), &second_end_beam_options, &second_from, &second_to, END_BEAM_WIDTH,
                                     CENTRE_BEAM_HEIGHT, 0.0f);
                auto* const builder = context->builder;
                builder->push_matrix();
                builder->rotate_around_z(engine::radians(90.0f));
                auto const first_side_beam_options = side_beam_options;
                Point const third_from = {.x = end_height, .y = -SIDE_BEAM_Y, .z = -SIDE_BEAM_HALF_LENGTH};
                Point const third_to = {.x = end_height, .y = -SIDE_BEAM_Y, .z = SIDE_BEAM_HALF_LENGTH};
                context->add_context_box_beam(context->output->minetrain_tie_material(), &first_side_beam_options, &third_from, &third_to, SIDE_BEAM_WIDTH,
                                     SIDE_BEAM_HEIGHT, 0.0f);
                auto const second_side_beam_options = side_beam_options;
                Point const fourth_from = {.x = end_height, .y = SIDE_BEAM_Y, .z = -SIDE_BEAM_HALF_LENGTH};
                Point const fourth_to = {.x = end_height, .y = SIDE_BEAM_Y, .z = SIDE_BEAM_HALF_LENGTH};
                context->add_context_box_beam(context->output->minetrain_tie_material(), &second_side_beam_options, &fourth_from, &fourth_to, SIDE_BEAM_WIDTH,
                                     SIDE_BEAM_HEIGHT, 0.0f);
                builder->pop_matrix();
                context->place_oriented(&DOWNWARD_DIRECTION, 0, -END_BOLT_X, end_height, END_BOLT_HEIGHT, BOLT_SPREAD);
                context->place_oriented(&DOWNWARD_DIRECTION, 0, END_BOLT_X, end_height, END_BOLT_HEIGHT, BOLT_SPREAD);
                context->place_oriented(&UPWARD_DIRECTION, 1, -END_BOLT_X, end_height, -END_BOLT_HEIGHT, BOLT_SPREAD);
                context->place_oriented(&UPWARD_DIRECTION, 1, END_BOLT_X, end_height, -END_BOLT_HEIGHT, BOLT_SPREAD);
            }
        }
        stop = !(ready && first_pair_plain && places_cross_beams);
    }
    auto const fourth = context->at_piece_end;
    if (stop || (fourth && context->step_length < 0.3)) {
        finish();
        return;
    }
    auto const profile_options = context->level == TrackMeshLevel::highest ? level_zero_profile_options : ProfileBeamOption::noisy_texture;
    auto const bar_height = base_height - 0.02f;
    Point first_middle = {.x = -BAR_X, .y = bar_height, .z = 0.0f};
    Point second_middle = {.x = BAR_X, .y = bar_height, .z = 0.0f};
    auto const third = context->at_piece_start;
    if (first_pair_plain && !first_pair_marked) {
        auto lower_depth = 0.0f;
        auto upper_depth = 0.0f;
        auto proceeds = true;
        if (third || fourth) {
            auto const value_selects_third = (value & ~2) == 0 && third;
            auto const pair_selects_fourth = (second_pair & ~2) == 0 && fourth;
            proceeds = value_selects_third || pair_selects_fourth;
        } else {
            lower_depth = -0.005f;
            upper_depth = 0.005f;
        }
        if (proceeds) {
            auto inverse = context->frame;
            inverse.invert_rigid();
            auto const start_frame = context->start_frame;
            auto const end_frame = context->end_frame;
            auto const first_start = local_point(inverse, start_frame, {.x = -BAR_X, .y = bar_height, .z = lower_depth});
            auto const first_end = local_point(inverse, end_frame, {.x = -BAR_X, .y = bar_height, .z = upper_depth});
            auto const second_start = local_point(inverse, start_frame, {.x = BAR_X, .y = bar_height, .z = lower_depth});
            auto const second_end = local_point(inverse, end_frame, {.x = BAR_X, .y = bar_height, .z = upper_depth});
            if (!fourth) {
                first_middle = {.x = (first_start.x + first_end.x) * 0.5f, .y = (first_start.y + first_end.y) * 0.5f,
                                .z = (first_start.z + first_end.z) * 0.5f};
                second_middle = {.x = (second_start.x + second_end.x) * 0.5f, .y = (second_start.y + second_end.y) * 0.5f,
                                 .z = (second_start.z + second_end.z) * 0.5f};
            }
            auto const first_profile_beam_options = profile_options;
            context->add_context_profile_beam(context->output->tie_material(), &first_profile_beam_options, &first_start, &first_end, PROFILE_WIDTH,
                                     PROFILE_WIDTH, PROFILE_THICKNESS, engine::radians(180.0f));
            auto const second_profile_beam_options = profile_options;
            context->add_context_profile_beam(context->output->tie_material(), &second_profile_beam_options, &second_start, &second_end, PROFILE_WIDTH,
                                     PROFILE_WIDTH, PROFILE_THICKNESS, engine::radians(-90.0f));
            if (!third) {
                context->place_minetrain_rail_bolt(first_start, BOLT_DEPTH_LOWER);
                context->place_minetrain_rail_bolt(second_start, BOLT_DEPTH_LOWER);
            }
            if (!fourth) {
                context->place_minetrain_rail_bolt(first_end, BOLT_DEPTH_UPPER);
                context->place_minetrain_rail_bolt(second_end, BOLT_DEPTH_UPPER);
            }
        }
    }
    if (third) {
        finish();
        return;
    }
    if (fourth) {
        context->place_minetrain_rail_bolt(first_middle, CENTRE_BOLT_UPPER);
        context->place_minetrain_rail_bolt(second_middle, CENTRE_BOLT_UPPER);
        context->place_minetrain_rail_bolt(first_middle, CENTRE_BOLT_LOWER);
        context->place_minetrain_rail_bolt(second_middle, CENTRE_BOLT_LOWER);
    } else {
        context->place_minetrain_rail_bolt(first_middle, 0.0f);
        context->place_minetrain_rail_bolt(second_middle, 0.0f);
    }
    auto const centre_x = (first_middle.x + second_middle.x) * 0.5f;
    auto const centre_y = (first_middle.y + second_middle.y) * 0.5f;
    auto const centre_z = (first_middle.z + second_middle.z) * 0.5f;
    auto const delta_x = second_middle.x - first_middle.x;
    auto const delta_y = second_middle.y - first_middle.y;
    auto const delta_z = second_middle.z - first_middle.z;
    auto const length = std::sqrt(delta_x * delta_x + delta_y * delta_y + delta_z * delta_z);
    Point reach = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    if (!(length < 0x1p-22f)) {
        auto const scale = 1.0f / length;
        reach = {.x = (delta_x * scale) * CENTRE_BEAM_REACH, .y = (delta_y * scale) * CENTRE_BEAM_REACH, .z = (delta_z * scale) * CENTRE_BEAM_REACH};
    }
    Point const beam_to = {.x = centre_x + reach.x, .y = (centre_y + reach.y) + CENTRE_BEAM_LIFT, .z = centre_z + reach.z};
    Point const beam_from = {.x = centre_x - reach.x, .y = (centre_y - reach.y) + CENTRE_BEAM_LIFT, .z = centre_z - reach.z};
    auto const options = capped_beam_options;
    context->add_context_box_beam(context->output->minetrain_tie_material(), &options, &beam_from, &beam_to, 0.22f,
                         CENTRE_BEAM_HEIGHT, 0.0f);
    finish();
}

}
