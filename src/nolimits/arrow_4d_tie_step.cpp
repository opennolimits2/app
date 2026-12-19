#include "nolimits/arrow_4d_track_style.hpp"

#include "engine/matrix.hpp"
#include "nolimits/arrow_4d_slot_boundary.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_styles.hpp"

#include <array>
#include <cstdint>

namespace nolimits {

namespace {

using Frame = engine::Matrix4x3rm<float>;

constexpr float LOWERED_OFFSET = -0.001f;
constexpr float RAISED_OFFSET = 0.001f;

constexpr float FLANGE_X_OFFSET = 0.4572f;

constexpr float BOLT_Z = 0.04f;
constexpr float BOLT_SPREAD = 0.03f;
constexpr float BOLT_OUTER_X = 0.862f;
constexpr float BOLT_MIDDLE_X = 0.76199996f;
constexpr float BOLT_FAR_Y = -0.8f;
constexpr float BOLT_NEAR_Y = -0.4f;
constexpr float END_RING_X = 0.962f;

struct BoltPosition {
    float x;
    float y;
};

constexpr std::array<BoltPosition, 9> BOLT_POSITIONS = {{
    {.x = 0.0f, .y = BOLT_FAR_Y},
    {.x = -BOLT_OUTER_X, .y = BOLT_FAR_Y},
    {.x = BOLT_OUTER_X, .y = BOLT_FAR_Y},
    {.x = -BOLT_OUTER_X, .y = BOLT_NEAR_Y},
    {.x = BOLT_OUTER_X, .y = BOLT_NEAR_Y},
    {.x = BOLT_MIDDLE_X, .y = 0.0f},
    {.x = BOLT_OUTER_X, .y = 0.0f},
    {.x = -BOLT_MIDDLE_X, .y = 0.0f},
    {.x = -BOLT_OUTER_X, .y = 0.0f},
}};

ModelPlacementParameters offset_parameters(float vertical_offset) {
    ModelPlacementParameters parameters;
    parameters.vertical_offset = vertical_offset;
    return parameters;
}

void place_bolts(TrackMeshContext* context) {
    for (auto const& position : BOLT_POSITIONS) {
        context->place(0, position.x, position.y, BOLT_Z, BOLT_SPREAD);
    }
}

}

void TrackMeshContext::place_arrow_4d_nuts() {
    for (auto const& position : BOLT_POSITIONS) {
        place_rotated_half_turn(1, position.x, position.y, BOLT_Z, BOLT_SPREAD);
    }
}

void Arrow4DTrackStyle::build_tie_step(TrackMeshContext const* tie_context) const {
    auto* const context = const_cast<TrackMeshContext*>(tie_context);
    auto const previous_slot = context->previous_slot;
    auto const slot = context->current_slot;
    auto const next_slot = context->next_slot;
    auto const boundary_before = slot_boundary(slot, previous_slot);
    auto const boundary_after = slot_boundary(slot, next_slot);
    auto const fourth = context->at_piece_end;
    auto const second = context->open_end;
    auto const third = context->at_piece_start;
    auto const first = context->open_start;
    auto const edge = context->first_requested && context->step_index == 1 && !first && previous_slot != TRANSPORT_DEFAULT_SLOT;
    Frame const moved_frame = {
        .rows = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, static_cast<float>(context->four_dimensional_parameter)}, {0.0f, 0.0f, 1.0f, 0.0f}}}};

    auto const place_framed_models = [&](bool start_model, bool end_model, bool end_bolts, bool start_nuts, bool chain_mount) {
        auto* const builder = context->builder;
        builder->push_matrix();
        builder->multiply(moved_frame);
        if (start_model || end_model) {
            auto const start_parameters = offset_parameters(LOWERED_OFFSET);
            auto const end_parameters = offset_parameters(RAISED_OFFSET);
            if (start_model) {
                place_best_or_good(context, "crossties/4DXTIE_start_best.3DS", "crossties/4DXTIE_start_good.3DS", start_parameters);
                if (start_nuts) {
                    context->place_rotated_half_turn(1, -END_RING_X, 0.0f, BOLT_Z, BOLT_SPREAD);
                    context->place_rotated_half_turn(1, END_RING_X, 0.0f, BOLT_Z, BOLT_SPREAD);
                }
            }
            if (end_model) {
                place_best_or_good(context, "crossties/4DXTIE_end_best.3DS", "crossties/4DXTIE_end_good.3DS", end_parameters);
                if (end_bolts) {
                    context->place(0, -END_RING_X, 0.0f, BOLT_Z, BOLT_SPREAD);
                    context->place(0, END_RING_X, 0.0f, BOLT_Z, BOLT_SPREAD);
                }
            }
        } else if (slot == SINGLE_SPINE_LOW_STRESS_SLOT || slot == TRANSPORT_DEFAULT_SLOT) {
            place_by_level(context, "crossties/4DXTIE_thin_best.3DS", "crossties/4DXTIE_thin_good.3DS", "crossties/4DXTIE_thin_normal.3DS");
        } else {
            place_by_level(context, "crossties/4DXTIE_thick_best.3DS", "crossties/4DXTIE_thick_good.3DS", "crossties/4DXTIE_thick_normal.3DS");
        }
        builder->pop_matrix();
        auto const flagged = context->anti_rollback || context->chain_lift;
        if (flagged && chain_mount && (context->level == TrackMeshLevel::highest || context->level == TrackMeshLevel::high)) {
            ModelPlacementParameters parameters;
            parameters.places_bolts = context->level == TrackMeshLevel::highest;
            if (context->current_slot == TRANSPORT_DEFAULT_SLOT) {
                place_path(context, "base:data/coasterstyles/4d/tie_4d_chain_mount.lwo", parameters);
            }
        }
    };

    auto const place_bolts_and_nuts = [&](bool second_phase, bool nuts, bool end_model, bool start_model) {
        place_bolts(context);
        if (nuts) {
            context->place_arrow_4d_nuts();
        }
        if (second_phase) {
            place_framed_models(start_model, end_model, true, nuts, false);
        }
    };

    if (SINGLE_SPINE_SLOT <= slot && slot <= DOUBLE_SPINE_HIGH_STRESS_SLOT) {
        auto const narrow = slot <= SINGLE_SPINE_LOW_STRESS_SLOT;
        auto const capped = edge && (!fourth || !second);
        auto const place_flanges = [&](bool nuts) {
            if (narrow) {
                context->place_arrow_4d_flange(nuts, 0.0f);
                return;
            }
            context->place_arrow_4d_flange(nuts, -FLANGE_X_OFFSET);
            context->place_arrow_4d_flange(nuts, FLANGE_X_OFFSET);
        };
        if (third) {
            if (!boundary_before) {
                place_flanges(true);
            }
            if (capped) {
                place_bolts_and_nuts(false, true, true, edge);
            }
            return;
        }
        if (fourth) {
            if (!boundary_after) {
                place_flanges(false);
            }
            if (capped) {
                place_bolts_and_nuts(false, true, true, edge);
            }
            return;
        }
        if (edge) {
            auto const start_parameters = offset_parameters(LOWERED_OFFSET);
            auto const end_parameters = offset_parameters(RAISED_OFFSET);
            if (narrow) {
                place_best_or_good(context, "crossties/4DTIE_ver1_start_best.3DS", "crossties/4DTIE_ver1_start_good.3DS", start_parameters);
                place_best_or_good(context, "crossties/4DTIE_ver1_end_best.3DS", "crossties/4DTIE_ver1_end_good.3DS", end_parameters);
            } else {
                ModelPlacementParameters const parameters;
                place_best_or_good(context, "crossties/4DTIE_ver3_start_best.3DS", "crossties/4DTIE_ver3_start_good.3DS", parameters);
                place_best_or_good(context, "crossties/4DTIE_ver3_end_best.3DS", "crossties/4DTIE_ver3_end_good.3DS", parameters);
            }
            if (capped) {
                place_bolts_and_nuts(true, true, true, true);
                return;
            }
            place_framed_models(true, true, false, false, false);
            return;
        }
        if (slot == 0) {
            place_by_level(context, "crossties/4DTIE_ver2_best.3DS", "crossties/4DTIE_ver2_good.3DS", "crossties/4DTIE_ver2_normal.3DS");
        } else if (slot == 1) {
            place_by_level(context, "crossties/4DTIE_ver1_best.3DS", "crossties/4DTIE_ver1_good.3DS", "crossties/4DTIE_ver1_normal.3DS");
        } else {
            place_by_level(context, "crossties/4DTIE_ver3_best.3DS", "crossties/4DTIE_ver3_good.3DS", "crossties/4DTIE_ver3_normal.3DS");
        }
        if (capped) {
            place_bolts_and_nuts(true, true, false, false);
            return;
        }
        place_framed_models(false, false, false, false, false);
        return;
    }
    if (slot != 4) {
        return;
    }
    if (third) {
        auto const with_end = boundary_before && !first;
        {
            auto const start_parameters = offset_parameters(LOWERED_OFFSET);
            auto const end_parameters = offset_parameters(RAISED_OFFSET);
            place_best_or_good(context, "crossties/4DTIE_ver4_start_best.3DS", "crossties/4DTIE_ver4_start_good.3DS", start_parameters);
            if (with_end) {
                place_best_or_good(context, "crossties/4DTIE_ver4_end_best.3DS", "crossties/4DTIE_ver4_end_good.3DS", end_parameters);
            }
        }
        if (with_end) {
            place_bolts_and_nuts(true, true, true, true);
            return;
        }
        if (first) {
            place_framed_models(true, false, false, false, false);
            return;
        }
        context->place_arrow_4d_nuts();
        place_framed_models(true, false, true, true, false);
        return;
    }
    if (fourth) {
        auto const with_start = boundary_after && !second;
        {
            auto const start_parameters = offset_parameters(LOWERED_OFFSET);
            auto const end_parameters = offset_parameters(RAISED_OFFSET);
            if (with_start) {
                place_best_or_good(context, "crossties/4DTIE_ver4_start_best.3DS", "crossties/4DTIE_ver4_start_good.3DS", start_parameters);
            }
            place_best_or_good(context, "crossties/4DTIE_ver4_end_best.3DS", "crossties/4DTIE_ver4_end_good.3DS", end_parameters);
        }
        if (!second) {
            place_bolts_and_nuts(true, with_start, true, with_start);
            return;
        }
        place_framed_models(with_start, true, false, false, false);
        return;
    }
    place_by_level(context, "crossties/4DTIE_ver4_best.3DS", "crossties/4DTIE_ver4_good.3DS", "crossties/4DTIE_ver4_normal.3DS");
    place_framed_models(false, false, false, false, true);
}

}
