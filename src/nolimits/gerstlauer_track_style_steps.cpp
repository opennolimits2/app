#include "nolimits/gerstlauer1200_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/gerstlauer_airtime_track_style.hpp"
#include "nolimits/gerstlauer_track_mesh_options.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_styles.hpp"

#include <cmath>
#include <cstdint>

namespace nolimits {

namespace {

using Point = engine::Vector3<float>;

constexpr std::int32_t FLANGE_BOLT_COUNT = 6;

constexpr float SIDE_TUBE_REACH = 0.6f;
constexpr float SIDE_TUBE_DEPTH = -0.02f;
constexpr float SPAR_REACH = 0.47f;
constexpr float SPAR_END_REACH = 0.02f;
constexpr float SPAR_END_DEPTH = -0.75f;
constexpr float SPAR_END_HEIGHT_HIGH = 0.025f;
constexpr float SPAR_END_HEIGHT_LOW = -0.025f;
constexpr float SPAR_START_HEIGHT = 0.02f;
constexpr float TIE_TUBE_REACH = 0.6f;
constexpr float START_TUBE_DROP = -0.08f;
constexpr float START_TUBE_RISE = 0.08f;
constexpr float START_TUBE_RADIUS = 0.063f;
constexpr float FLANGE_DEPTH = -0.725f;
constexpr float FLANGE_RADIUS = 0.1525f;
constexpr float FLANGE_INNER_RADIUS = 0.08f;
constexpr float MIDDLE_BEAM_SIZE = 0.08f;
constexpr BoxBeamOption middle_beam_options_level_zero = BoxBeamOption::noisy_texture | BoxBeamOption::octagonal;
constexpr BoxBeamOption middle_beam_options_other_levels = BoxBeamOption::noisy_texture;

BoltFlangeParameters modern_flange_parameters() {
    return {.start_angle = 0.0f,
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

void add_spar_tubes(TrackMeshContext const* context, engine::Matrix4x3rm<float> const& first_matrix, engine::Matrix4x3rm<float> const& second_matrix,
                    bool leading) {
    if (leading) {
        context->add_tie_tube_between(first_matrix, {.x = SPAR_REACH, .y = SIDE_TUBE_DEPTH, .z = SIDE_TUBE_DEPTH}, second_matrix,
                                      {.x = SPAR_END_REACH, .y = SPAR_END_DEPTH, .z = SPAR_END_HEIGHT_HIGH});
        context->add_tie_tube_between(first_matrix, {.x = -SPAR_REACH, .y = SIDE_TUBE_DEPTH, .z = SIDE_TUBE_DEPTH}, second_matrix,
                                      {.x = -SPAR_END_REACH, .y = SPAR_END_DEPTH, .z = SPAR_END_HEIGHT_HIGH});
        return;
    }
    context->add_tie_tube_between(first_matrix, {.x = SPAR_END_REACH, .y = SPAR_END_DEPTH, .z = SPAR_END_HEIGHT_LOW}, second_matrix,
                                  {.x = SPAR_REACH, .y = SIDE_TUBE_DEPTH, .z = SPAR_START_HEIGHT});
    context->add_tie_tube_between(first_matrix, {.x = -SPAR_END_REACH, .y = SPAR_END_DEPTH, .z = SPAR_END_HEIGHT_LOW}, second_matrix,
                                  {.x = -SPAR_REACH, .y = SIDE_TUBE_DEPTH, .z = SPAR_START_HEIGHT});
}

}

void TrackMeshContext::add_tie_tube(Point const& from, Point const& to, float radius) const {
    add_context_tube_without_up_vectors(output->tie_material(), &from, &to, radius);
}

void TrackMeshContext::add_tie_tube_between(engine::Matrix4x3rm<float> const& first_frame, Point const& first_point, engine::Matrix4x3rm<float> const& second_frame,
                                            Point const& second_point) const {
    auto const from = transformed_point(first_frame, first_point);
    auto const to = transformed_point(second_frame, second_point);
    add_tie_tube(from, to, 0.038f);
}

void Gerstlauer1200TrackStyle::build_transformed(TrackMeshContext const* context) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    auto const kind = static_cast<std::uint32_t>(context->current_slot);
    if (kind - 3 >= 4) {
        TrackStyle::build_transformed(context);
        return;
    }
    auto const is_start = context->at_piece_start;
    auto const is_end = context->at_piece_end;
    std::uint32_t const next_in_range = 3 <= context->next_slot && context->next_slot <= 6 ? 1 : 0;
    std::uint32_t const value_in_range = 3 <= context->previous_slot && context->previous_slot <= 6 ? 1 : 0;
    auto const flange = modern_flange_parameters();
    auto const shifted = kind - 5;
    auto const word = context->carry->state;
    std::uint32_t previous = word & 1;
    auto const low_byte = word & 0xff;
    std::uint32_t pending;
    std::uint32_t original_chain;
    if (is_start) {
        original_chain = 0;
        pending = (shifted < 2 ? 1u : 0u) | ((low_byte & 2) >> 1);
    } else {
        original_chain = (low_byte >> 2) & 1;
        pending = (low_byte >> 1) & 1;
        if (is_end && kind - 4 < 3) {
            pending = (shifted > 1 ? 1u : 0u) & ((low_byte & 2) >> 1);
        }
    }
    std::uint32_t chain = 0;
    if (kind - 4 < 3 && !context->at_last_step) {
        engine::Matrix4x3rm<float> const first_matrix =
            context->at_first_step && context->first_range_type == TrackAttachmentType::rail_connector_tie_gap ? context->first_range_frame : context->frame;
        auto const second_frame_selected = context->step_index + 2 == context->step_count;
        engine::Matrix4x3rm<float> const second_matrix =
            second_frame_selected && context->second_range_type == TrackAttachmentType::rail_connector_tie_gap ? context->second_range_frame : context->end_frame;
        auto const begin_flag = context->at_first_step && context->first_requested;
        auto const end_flag = second_frame_selected && context->second_requested;
        previous = (begin_flag ? 1u : 0u) | (pending & (end_flag ? 0u : 1u));
        pending = previous ^ 1;
        if ((kind & ~2u) == 4) {
            auto const radius = shifted < 2 ? 0.05f : 0.04f;
            auto const reach = (word & 1) != 0 ? -SIDE_TUBE_REACH : SIDE_TUBE_REACH;
            context->add_tie_tube_between(first_matrix, {.x = reach, .y = SIDE_TUBE_DEPTH, .z = -radius}, second_matrix,
                                 {.x = -reach, .y = SIDE_TUBE_DEPTH, .z = radius});
        }
        chain = (shifted < 2 ? 1u : 0u) & pending;
        if (shifted <= 1) {
            context->narrow_gerstlauer_extents(first_matrix, second_matrix, begin_flag, end_flag);
            add_spar_tubes(context, first_matrix, second_matrix, previous != 0);
        }
        previous = (word & 1) == 0 ? 1 : 0;
    }
    if (is_start) {
        auto* const builder = context->builder;
        builder->push_matrix();
        builder->multiply(context->frame);
        {
            ModelPlacementParameters parameters;
            parameters.places_bolts = value_in_range;
            place_start_tie(context, parameters);
            context->add_tie_tube({.x = -TIE_TUBE_REACH, .y = 0.0f, .z = START_TUBE_DROP}, {.x = TIE_TUBE_REACH, .y = 0.0f, .z = START_TUBE_DROP},
                         START_TUBE_RADIUS);
            if (shifted <= 1 && 5 <= context->previous_slot && context->previous_slot <= 6) {
                mutable_context->place_nut_flange(FLANGE_BOLT_COUNT, context->output->main_material(), &flange, 0.0f, FLANGE_DEPTH, 0.0f, FLANGE_RADIUS,
                                                  FLANGE_INNER_RADIUS);
            }
            builder->pop_matrix();
        }
        context->finish_carry(previous, pending, chain);
        return;
    }
    if (is_end) {
        auto* const builder = context->builder;
        builder->push_matrix();
        builder->multiply(context->frame);
        {
            ModelPlacementParameters parameters;
            parameters.places_bolts = next_in_range;
            parameters.first_bolt_option = true;
            parameters.rotated_half_turn = true;
            place_start_tie(context, parameters);
            context->add_tie_tube({.x = -TIE_TUBE_REACH, .y = 0.0f, .z = START_TUBE_RISE}, {.x = TIE_TUBE_REACH, .y = 0.0f, .z = START_TUBE_RISE},
                         START_TUBE_RADIUS);
            if (shifted <= 1 && 5 <= context->next_slot && context->next_slot <= 6) {
                mutable_context->place_bolt_flange(FLANGE_BOLT_COUNT, context->output->main_material(), &flange, 0.0f, FLANGE_DEPTH, 0.0f, FLANGE_RADIUS,
                                                   FLANGE_INNER_RADIUS);
            }
            builder->pop_matrix();
        }
        context->finish_carry(previous, pending, chain);
        return;
    }
    auto* const builder = context->builder;
    builder->push_matrix();
    builder->multiply(context->frame);
    std::uint32_t not_capped = 1;
    if (context->at_first_step && context->first_range_type == TrackAttachmentType::rail_connector_tie_gap) {
        not_capped = 0;
    } else if (context->at_last_step) {
        not_capped = context->second_range_type != TrackAttachmentType::rail_connector_tie_gap ? 1 : 0;
    }
    if (not_capped != 0 && (kind != 5 || chain == 0 || original_chain != 0)) {
        if (shifted <= 1) {
            context->add_tie_tube({.x = -TIE_TUBE_REACH, .y = 0.0f, .z = 0.0f}, {.x = TIE_TUBE_REACH, .y = 0.0f, .z = 0.0f}, 0.06f);
        } else {
            auto* const material = context->output->tie_material();
            auto const options = context->level == TrackMeshLevel::highest ? middle_beam_options_level_zero : middle_beam_options_other_levels;
            Point const from = {.x = -TIE_TUBE_REACH, .y = SIDE_TUBE_DEPTH, .z = 0.0f};
            Point const to = {.x = TIE_TUBE_REACH, .y = SIDE_TUBE_DEPTH, .z = 0.0f};
            context->add_context_box_beam(material, &options, &from, &to, MIDDLE_BEAM_SIZE, MIDDLE_BEAM_SIZE, 0.0f);
        }
    }
    builder->pop_matrix();
    context->finish_carry(previous, pending, chain);
}

namespace {

constexpr float CROSS_TUBE_REACH = 0.45f;
constexpr float CROSS_TUBE_DEPTH = -0.02f;
constexpr float SPAR_INNER_REACH = 0.02f;
constexpr float SPAR_INNER_DEPTH = -0.83f;
constexpr float SPAR_INNER_RISE = 0.025f;
constexpr float SPAR_INNER_DROP = -0.025f;
constexpr float AIRTIME_FLANGE_DEPTH = -0.8f;

}

void TrackMeshContext::add_chained_cross_tube(engine::Matrix4x3rm<float> const& outer, engine::Matrix4x3rm<float> const& first, Point const& first_point,
                                              engine::Matrix4x3rm<float> const& second, Point const& second_point) const {
    auto const from = transformed_point(outer, transformed_point(first, first_point));
    auto const to = transformed_point(outer, transformed_point(second, second_point));
    add_tie_tube(from, to, 0.03f);
}

void TrackMeshContext::place_airtime_cross_tubes(engine::Matrix4x3rm<float> const* outer, engine::Matrix4x3rm<float> const* first,
                                                 engine::Matrix4x3rm<float> const* second, std::int32_t places_spars, std::int32_t mirrored,
                                                 std::int32_t leading, std::int32_t widened, bool chained) const {
    auto const reach = mirrored != 0 ? -CROSS_TUBE_REACH : CROSS_TUBE_REACH;
    add_chained_cross_tube(*outer, *first, {.x = reach, .y = CROSS_TUBE_DEPTH, .z = -0.03f}, *second,
                           {.x = -reach, .y = CROSS_TUBE_DEPTH, .z = 0.03f});
    if (places_spars == 0) {
        return;
    }
    auto const wide = chained || widened != 0;
    auto const spar_reach_value = wide ? 0.29f : 0.36f;
    auto height = wide ? 0.06f : 0.02f;
    auto* const gerstlauer_options = options != nullptr ? dynamic_cast<GerstlauerTrackMeshOptions*>(options) : nullptr;
    if (gerstlauer_options != nullptr) {
        auto const dx = first->rows[0][3] - second->rows[0][3];
        auto const dy = first->rows[1][3] - second->rows[1][3];
        auto const dz = first->rows[2][3] - second->rows[2][3];
        double const distance = std::sqrt(dz * dz + (dx * dx + dy * dy));
        if (first_requested && step_index == 1) {
            gerstlauer_options->first_extent_set = true;
            gerstlauer_options->first_extent = gerstlauer_options->first_extent < distance ? gerstlauer_options->first_extent : distance;
        }
        if (second_requested && at_piece_end) {
            gerstlauer_options->second_extent_set = true;
            gerstlauer_options->second_extent = gerstlauer_options->second_extent < distance ? gerstlauer_options->second_extent : distance;
        }
    }
    if (leading != 0) {
        height = -height;
        add_chained_cross_tube(*outer, *first, {.x = spar_reach_value, .y = CROSS_TUBE_DEPTH, .z = height}, *second,
                               {.x = SPAR_INNER_REACH, .y = SPAR_INNER_DEPTH, .z = SPAR_INNER_RISE});
        add_chained_cross_tube(*outer, *first, {.x = -spar_reach_value, .y = CROSS_TUBE_DEPTH, .z = height}, *second,
                               {.x = -SPAR_INNER_REACH, .y = SPAR_INNER_DEPTH, .z = SPAR_INNER_RISE});
        return;
    }
    add_chained_cross_tube(*outer, *first, {.x = SPAR_INNER_REACH, .y = SPAR_INNER_DEPTH, .z = SPAR_INNER_DROP}, *second,
                           {.x = spar_reach_value, .y = CROSS_TUBE_DEPTH, .z = height});
    add_chained_cross_tube(*outer, *first, {.x = -SPAR_INNER_REACH, .y = SPAR_INNER_DEPTH, .z = SPAR_INNER_DROP}, *second,
                           {.x = -spar_reach_value, .y = CROSS_TUBE_DEPTH, .z = height});
}

void GerstlauerAirtimeTrackStyle::build_transformed(TrackMeshContext const* context) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    std::uint32_t const end_without_second = context->at_piece_end && !context->open_end ? 1 : 0;
    std::uint32_t const start_without_first = context->at_piece_start && !context->open_start ? 1 : 0;
    auto const flange = modern_flange_parameters();
    auto const kind = static_cast<std::uint32_t>(context->current_slot);
    auto* const carry = context->carry;
    std::uint32_t const incoming_state = carry->state;
    std::uint32_t const incoming_chained = carry->chained;
    std::uint32_t chained = incoming_chained & 1;
    auto* const builder = context->builder;
    if (context->at_piece_start) {
        if (kind == 0) {
            chained = (static_cast<std::uint32_t>(context->previous_slot) | (incoming_chained & 1)) != 0 ? 1 : 0;
        }
        builder->push_matrix();
        builder->multiply(context->frame);
        {
            ModelPlacementParameters parameters;
            parameters.places_bolts = start_without_first;
            engine::FilePath const path("tie_start_best_2t.lwo");
            place_model(context, &path, &parameters);
            if ((kind | static_cast<std::uint32_t>(context->previous_slot)) == 0) {
                mutable_context->place_nut_flange(FLANGE_BOLT_COUNT, context->output->main_material(), &flange, 0.0f, AIRTIME_FLANGE_DEPTH, 0.0f,
                                                  FLANGE_RADIUS, FLANGE_INNER_RADIUS);
            }
            builder->pop_matrix();
        }
    } else if (context->at_piece_end) {
        if (kind == 0) {
            chained = (context->next_slot == 0 ? 1u : 0u) & incoming_chained;
        }
        builder->push_matrix();
        builder->multiply(context->frame);
        {
            ModelPlacementParameters parameters;
            parameters.places_bolts = end_without_second;
            parameters.first_bolt_option = true;
            parameters.rotated_half_turn = true;
            engine::FilePath const path("tie_start_best_2t.lwo");
            place_model(context, &path, &parameters);
            if ((kind | static_cast<std::uint32_t>(context->next_slot)) == 0) {
                mutable_context->place_bolt_flange(FLANGE_BOLT_COUNT, context->output->main_material(), &flange, 0.0f, AIRTIME_FLANGE_DEPTH, 0.0f,
                                                   FLANGE_RADIUS, FLANGE_INNER_RADIUS);
            }
            builder->pop_matrix();
        }
    } else {
        builder->push_matrix();
        builder->multiply(context->frame);
        auto place_beam = true;
        if (kind != 3 && kind != 1) {
            if (kind != 0) {
                place_beam = false;
            } else if ((incoming_chained & 1) == 0) {
                chained = 0;
            } else {
                chained = 1;
                place_beam = context->first_range_type == TrackAttachmentType::brake_tie_gap &&
                             context->second_range_type == TrackAttachmentType::brake_tie_gap && context->step_count == 1;
            }
        }
        if (place_beam) {
            auto* const material = context->output->tie_material();
            auto const options = context->level == TrackMeshLevel::highest ? middle_beam_options_level_zero : middle_beam_options_other_levels;
            Point const from = {.x = -CROSS_TUBE_REACH, .y = CROSS_TUBE_DEPTH, .z = 0.0f};
            Point const to = {.x = CROSS_TUBE_REACH, .y = CROSS_TUBE_DEPTH, .z = 0.0f};
            context->add_context_box_beam(material, &options, &from, &to, 0.08f, 0.1f, 0.0f);
        }
        builder->pop_matrix();
    }
    std::uint32_t bit = incoming_state & 1;
    auto const identity = engine::Matrix4x3rm<float>::identity();
    if (kind <= 3 && kind != 1) {
        std::int32_t const zero_kind = kind == 0 ? 1 : 0;
        if (context->at_first_step) {
            if (context->first_range_type == TrackAttachmentType::rail_connector_tie_gap) {
                auto const inverted = chained ^ 1;
                context->place_airtime_cross_tubes(&identity, &context->first_range_frame, &context->frame, zero_kind, static_cast<std::int32_t>(bit),
                                          static_cast<std::int32_t>(chained), 0, context->at_piece_end && inverted != 0);
                chained = kind == 0 ? inverted : chained;
                bit = bit == 0 ? 1 : 0;
            }
        } else if (context->step_index >= 1) {
            auto const inverted = chained ^ 1;
            context->place_airtime_cross_tubes(&identity, &context->start_frame, &context->frame, zero_kind, static_cast<std::int32_t>(bit),
                                      static_cast<std::int32_t>(chained), static_cast<std::int32_t>(chained & (context->step_index == 1 ? 1u : 0u)),
                                      context->at_piece_end && inverted != 0);
            chained = kind == 0 ? inverted : chained;
            bit = bit == 0 ? 1 : 0;
        }
        if (context->at_last_step && context->second_range_type == TrackAttachmentType::rail_connector_tie_gap) {
            context->place_airtime_cross_tubes(&identity, &context->frame, &context->second_range_frame, zero_kind, static_cast<std::int32_t>(bit),
                                      static_cast<std::int32_t>(chained),
                                      static_cast<std::int32_t>(chained & (context->at_piece_start ? 1u : 0u)), false);
            chained = static_cast<std::uint32_t>(zero_kind) ^ chained;
            bit = bit == 0 ? 1 : 0;
        } else {
            bit = bit != 0 ? 1 : 0;
        }
    }
    carry->state = bit;
    carry->chained = chained;
}

}
