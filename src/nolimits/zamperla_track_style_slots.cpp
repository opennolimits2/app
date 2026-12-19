#include "nolimits/zamperla_junior800_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/zamperla_thunderbolt1300_track_style.hpp"

#include <cstdint>

namespace nolimits {

namespace {

constexpr float THUNDERBOLT_FLANGE_DIAMETER = 0.1f;
constexpr std::int32_t THUNDERBOLT_FLANGE_COUNT = 12;
constexpr float THUNDERBOLT_FLANGE_HEIGHT = -0.45f;
constexpr float THUNDERBOLT_FLANGE_RADIUS = 0.26f;
constexpr float THUNDERBOLT_FLANGE_INNER_RADIUS = 0.2f;
constexpr float JUNIOR_FLANGE_HEIGHT = -0.3f;
constexpr float JUNIOR_FLANGE_RADIUS = 0.18f;
constexpr float JUNIOR_FLANGE_INNER_RADIUS = 0.125f;

template <typename Style>
engine::Vector2<float> const*branching_rail_position(Style const* style, std::uint32_t index, bool branching) {
    auto const* const branch = index > 1 ? nullptr : &style->rail_points[index == 0 ? 0 : 2];
    auto const* const straight = index > 2 ? nullptr : &style->rail_points[index];
    return branching ? branch : straight;
}

}

engine::Vector2<float> const*ZamperlaJunior800TrackStyle::rail_position(std::uint32_t index, std::int32_t slot) const {
    return branching_rail_position(this, index, slot != 0);
}

engine::Vector2<float> const*ZamperlaThunderbolt1300TrackStyle::rail_position(std::uint32_t index, std::int32_t slot) const {
    return branching_rail_position(this, index, slot == 1);
}

void ZamperlaThunderbolt1300TrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    auto const current_slot = context->current_slot;
    auto const flange_parameters = BoltFlangeParameters{.start_angle = engine::radians(90.0f),
                                                        .bolt_size = 0.0f,
                                                        .diameter_override = THUNDERBOLT_FLANGE_DIAMETER,
                                                        .reversed = false,
                                                        .adds_wedge_heads = false,
                                                        .places_bolts = true,
                                                        .skips_plate = false,
                                                        .sinks_into_tube = false,
                                                        .low_render_layer = false,
                                                        .overrides_diameter = false};
    if (context->at_piece_start) {
        if (current_slot == 0 && !context->open_start && current_slot == context->previous_slot &&
            context->level != TrackMeshLevel::medium) {
            auto* const material = context->output->main_material();
            mutable_context->place_nut_flange(THUNDERBOLT_FLANGE_COUNT, material, &flange_parameters, 0.0f, THUNDERBOLT_FLANGE_HEIGHT, 0.0f,
                                              THUNDERBOLT_FLANGE_RADIUS, THUNDERBOLT_FLANGE_INNER_RADIUS);
        }
        ModelPlacementParameters parameters;
        parameters.places_bolts = !context->open_start;
        engine::FilePath const path("tie_1300_start_best.lwo");
        place_model(context, &path, &parameters);
        return;
    }
    if (context->at_piece_end) {
        if (current_slot == 0 && !context->open_end && current_slot == context->next_slot &&
            context->level != TrackMeshLevel::medium) {
            auto* const material = context->output->main_material();
            mutable_context->place_bolt_flange(THUNDERBOLT_FLANGE_COUNT, material, &flange_parameters, 0.0f, THUNDERBOLT_FLANGE_HEIGHT, 0.0f,
                                               THUNDERBOLT_FLANGE_RADIUS, THUNDERBOLT_FLANGE_INNER_RADIUS);
        }
        ModelPlacementParameters parameters;
        parameters.places_bolts = !context->open_end;
        engine::FilePath const path("tie_1300_end_best.lwo");
        place_model(context, &path, &parameters);
        return;
    }
    ModelPlacementParameters const parameters;
    if (current_slot == 0) {
        engine::FilePath const path("tie_1300_best.lwo");
        place_model(context, &path, &parameters);
        return;
    }
    engine::FilePath const path("tie_1300_2tube_best.lwo");
    place_model(context, &path, &parameters);
}

void ZamperlaJunior800TrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    auto const current_slot = context->current_slot;
    auto const flange_parameters = BoltFlangeParameters{.start_angle = engine::radians(90.0f),
                                                        .bolt_size = 0.0f,
                                                        .diameter_override = THUNDERBOLT_FLANGE_DIAMETER,
                                                        .reversed = false,
                                                        .adds_wedge_heads = false,
                                                        .places_bolts = true,
                                                        .skips_plate = false,
                                                        .sinks_into_tube = false,
                                                        .low_render_layer = false,
                                                        .overrides_diameter = false};
    if (context->at_piece_start) {
        if (!context->open_start && current_slot == 0 && context->previous_slot == current_slot) {
            auto* const material = context->output->main_material();
            mutable_context->place_nut_flange(THUNDERBOLT_FLANGE_COUNT, material, &flange_parameters, 0.0f, JUNIOR_FLANGE_HEIGHT, 0.0f,
                                              JUNIOR_FLANGE_RADIUS, JUNIOR_FLANGE_INNER_RADIUS);
        }
        ModelPlacementParameters parameters;
        parameters.places_bolts = !context->open_start;
        engine::FilePath const path("zamjr_tie_2pipe_start_best.lwo");
        place_model(context, &path, &parameters);
        return;
    }
    if (context->at_piece_end) {
        if (!context->open_end && current_slot == 0 && current_slot == context->next_slot) {
            auto* const material = context->output->main_material();
            mutable_context->place_bolt_flange(THUNDERBOLT_FLANGE_COUNT, material, &flange_parameters, 0.0f, JUNIOR_FLANGE_HEIGHT, 0.0f,
                                               JUNIOR_FLANGE_RADIUS, JUNIOR_FLANGE_INNER_RADIUS);
        }
        ModelPlacementParameters parameters;
        parameters.places_bolts = !context->open_end;
        engine::FilePath const path("zamjr_tie_2pipe_end_best.lwo");
        place_model(context, &path, &parameters);
        return;
    }
    ModelPlacementParameters const parameters;
    auto const level = context->level;
    if (current_slot != 0) {
        switch (level) {
        case TrackMeshLevel::medium: {
            engine::FilePath const path("zamjr_tie_2pipe_normal.lwo");
            place_model(context, &path, &parameters);
            break;
        }
        case TrackMeshLevel::high: {
            engine::FilePath const path("zamjr_tie_2pipe_good.lwo");
            place_model(context, &path, &parameters);
            break;
        }
        case TrackMeshLevel::highest: {
            engine::FilePath const path("zamjr_tie_2pipe_best.lwo");
            place_model(context, &path, &parameters);
            break;
        }
        default:
            break;
        }
        return;
    }
    switch (level) {
    case TrackMeshLevel::medium: {
        engine::FilePath const path("zamjr_tie_3pipe_normal.lwo");
        place_model(context, &path, &parameters);
        break;
    }
    case TrackMeshLevel::high: {
        engine::FilePath const path("zamjr_tie_3pipe_good.lwo");
        place_model(context, &path, &parameters);
        break;
    }
    case TrackMeshLevel::highest: {
        engine::FilePath const path("zamjr_tie_3pipe_best.lwo");
        place_model(context, &path, &parameters);
        break;
    }
    default:
        break;
    }
}

}
