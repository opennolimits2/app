#include "nolimits/schwarzkopf_classic_track_style.hpp"

#include "engine/linear_algebra.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_styles.hpp"

#include <array>
#include <cstdint>

namespace nolimits {

namespace {

constexpr float BEAM_HALF_LENGTH = 0.45f;
constexpr float EDGE_BEAM_THICKNESS = 0.07f;
constexpr float NEAR_HEIGHT = 0.08f;
constexpr float FAR_HEIGHT = 0.13f;
constexpr float STEP_END_HEIGHT = 0.18f;
constexpr std::int32_t CHAIN_BOX_MINIMUM_STEPS = 11;

constexpr std::array BOLT_OFFSETS = {
    0.26f,
    0.34f,
    -0.26f,
    -0.34f,
};
constexpr float BOLT_HEIGHT = 0.005f;
constexpr float BOLT_DEPTH = 0.1f;
constexpr float BOLT_SPREAD = 0.023f;

void place_start_bolts(TrackMeshContext* context) {
    for (auto const offset : BOLT_OFFSETS) {
        context->place_rotated_half_turn(1, offset, BOLT_HEIGHT, BOLT_DEPTH, BOLT_SPREAD);
    }
}

void place_end_bolts(TrackMeshContext* context) {
    for (auto const offset : BOLT_OFFSETS) {
        context->place(0, offset, BOLT_HEIGHT, BOLT_DEPTH, BOLT_SPREAD);
    }
}

void place_odd_step_beam(TrackMeshContext const* context) {
    auto inverse = context->frame;
    inverse.invert_rigid();
    auto const first_height = context->step_index == 1 && context->first_requested ? -STEP_END_HEIGHT : -NEAR_HEIGHT;
    auto const second_height =
        !context->second_requested ? NEAR_HEIGHT : (context->step_index == context->step_count - 2 ? STEP_END_HEIGHT : NEAR_HEIGHT);
    auto const start = transformed_point(context->start_frame, {.x = -BEAM_HALF_LENGTH, .y = 0.0f, .z = first_height});
    auto const end = transformed_point(context->end_frame, {.x = BEAM_HALF_LENGTH, .y = 0.0f, .z = second_height});
    context->place_schwarzkopf_beam(transformed_point(inverse, start), transformed_point(inverse, end), EDGE_BEAM_THICKNESS);
}

void place_range_end_beam(TrackMeshContext const* context, bool at_first, bool at_last) {
    auto inverse = context->frame;
    inverse.invert_rigid();
    auto const& from_frame = at_first ? context->first_range_frame : context->frame;
    auto const& to_frame = at_last ? context->second_range_frame : context->frame;
    auto const from_height = at_first ? -FAR_HEIGHT : -NEAR_HEIGHT;
    auto const to_height = at_last ? FAR_HEIGHT : NEAR_HEIGHT;
    auto const start = transformed_point(from_frame, {.x = -BEAM_HALF_LENGTH, .y = 0.0f, .z = from_height});
    auto const end = transformed_point(to_frame, {.x = BEAM_HALF_LENGTH, .y = 0.0f, .z = to_height});
    context->place_schwarzkopf_beam(transformed_point(inverse, start), transformed_point(inverse, end), EDGE_BEAM_THICKNESS);
}

}

void TrackMeshContext::place_schwarzkopf_flat_beam() const {
    place_schwarzkopf_beam({.x = -BEAM_HALF_LENGTH, .y = 0.0f, .z = 0.0f}, {.x = BEAM_HALF_LENGTH, .y = 0.0f, .z = 0.0f}, 0.08f);
}

void SchwarzkopfClassicTrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    if (context->at_piece_start) {
        if (!context->open_start && context->level == TrackMeshLevel::highest) {
            place_start_bolts(mutable_context);
        }
        place_tie(context, "crosstie_start_best.lwo");
        return;
    }
    if (context->at_piece_end) {
        if (!context->open_end && context->level == TrackMeshLevel::highest) {
            place_end_bolts(mutable_context);
        }
        place_tie(context, "crosstie_end_best.lwo");
        return;
    }
    auto const odd_step = (context->step_index & 1) != 0;
    switch (static_cast<std::uint32_t>(context->current_slot)) {
    case 0:
    case 4:
        if (odd_step) {
            if (context->level != TrackMeshLevel::highest && context->level != TrackMeshLevel::high) {
                place_tie(context, "crosstie_norm.lwo");
            } else {
                place_tie(context, "crosstie_best.lwo");
            }
            return;
        }
        if (context->current_slot != 4 || (context->level != TrackMeshLevel::highest && context->level != TrackMeshLevel::high)) {
            return;
        }
        if (context->step_count >= CHAIN_BOX_MINIMUM_STEPS &&
            static_cast<std::uint32_t>(context->step_index) == ((static_cast<std::uint32_t>(context->step_count) >> 1) & 0x7ffffffeu)) {
            place_tie(context, "crosstie_chainbox.lwo");
            return;
        }
        place_tie(context, "crosstie_even_best.lwo");
        return;
    case 1:
        if (odd_step) {
            place_odd_step_beam(context);
            return;
        }
        context->place_schwarzkopf_flat_beam();
        {
            auto const at_first = context->at_first_step && context->first_range_type == TrackAttachmentType::rail_connector_tie_gap;
            auto const at_last = context->at_last_step && context->second_range_type == TrackAttachmentType::rail_connector_tie_gap;
            if (at_first || at_last) {
                place_range_end_beam(context, at_first, at_last);
            }
        }
        return;
    case 2:
        if (odd_step) {
            place_tie(context, "crosstie_boxtube_even_best.lwo");
        } else {
            place_tie(context, "crosstie_boxtube_best.lwo");
        }
        return;
    case 3:
        context->place_schwarzkopf_flat_beam();
        return;
    default:
        return;
    }
}

}
