#include "nolimits/vekoma_mk1100_old_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/vekoma_mk1300_track_style.hpp"
#include "nolimits/vekoma_mk700_track_style.hpp"
#include "nolimits/vekoma_mk900_track_style.hpp"
#include "nolimits/vekoma_mk906_track_style.hpp"

#include <cstdint>
#include <optional>

namespace nolimits {

namespace {

struct CustomMK700TrackTieParams : engine::BaseObject {
    bool variant = false;
};

constexpr float MK1300_FLANGE_DIAMETER = 0.1f;
constexpr std::int32_t MK1300_FLANGE_COUNT = 20;
constexpr float MK1300_FLANGE_HEIGHT = -0.36f;
constexpr float MK1300_FLANGE_RADIUS = 0.32f;
constexpr float MK1300_FLANGE_INNER_RADIUS = 0.24f;
constexpr std::int32_t MK906_FLANGE_COUNT = 12;
constexpr float MK906_FLANGE_HEIGHT = -0.3f;
constexpr float MK906_FLANGE_RISE = 0.03f;
constexpr float MK906_FLANGE_RADIUS = 0.225f;
constexpr float MK906_FLANGE_INNER_RADIUS = 0.17f;
constexpr std::int32_t MK1100_FLANGE_COUNT = 20;
constexpr float MK1100_FLANGE_HEIGHT = -0.3f;
constexpr float MK1100_FLANGE_RADIUS = 0.28f;
constexpr float MK1100_FLANGE_INNER_RADIUS = 0.2f;
constexpr std::int32_t MK700_FLANGE_COUNT = 12;
constexpr float MK700_FLANGE_RADIUS_FACTOR = 1.42f;
constexpr std::int32_t MK900_FLANGE_COUNT = 12;
constexpr float MK900_FLANGE_HEIGHT = -0.3f;
constexpr float MK900_FLANGE_RISE = 0.03f;
constexpr float MK900_START_FLANGE_RADIUS = 0.225f;
constexpr float MK900_END_FLANGE_RADIUS = 0.22f;
constexpr float MK900_FLANGE_INNER_RADIUS = 0.17f;

constexpr CrossTieFlag mk1100_cross_tie_flags = CrossTieFlag::level_two | CrossTieFlag::level_three | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;
constexpr CrossTieFlag mk700_center_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::ties_at_ends | CrossTieFlag::odd_step_count | CrossTieFlag::level_zero_color_map;
constexpr CrossTieFlag mk700_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::ties_at_ends | CrossTieFlag::level_zero_color_map;
constexpr CrossTieFlag mk700_variant_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::level_zero_color_map;

constexpr double MK1100_CENTER_OFFSET = -0.47;
constexpr double MK1100_INVERTED_CENTER_OFFSET = 0.47;

}

engine::Vector3<double> VekomaMK900TrackStyle::center_offset(Segment const*, std::int32_t) const {
    return signed_center_offset(MK1100_CENTER_OFFSET, MK1100_INVERTED_CENTER_OFFSET);
}

engine::Vector3<double> VekomaMK1100OldTrackStyle::center_offset(Segment const*, std::int32_t) const {
    return signed_center_offset(MK1100_CENTER_OFFSET, MK1100_INVERTED_CENTER_OFFSET);
}

void VekomaMK1100OldTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                       TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                       double piece_end, double) const {
    auto const height = center_tube_height;
    build_tube_segment_meshes(
        job_state, table, segment, context, piece_length, piece_start, piece_end, 0.07f,
        [height] { return std::optional<CenterTube>(CenterTube{.radius = 0.2f, .third_scale = height}); },
        mk1100_cross_tie_flags, [this](Segment const* measured) { return static_cast<double>(spine_weight(measured)); });
}

void VekomaMK1300TrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                    TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                    double piece_end, double) const {
    auto const center_tube_scale = !core.inverted ?-0.36f : 0.36f;
    build_tube_segment_meshes(
        job_state, table, segment, context, piece_length, piece_start, piece_end, 0.084f,
        [center_tube_scale] { return std::optional<CenterTube>(CenterTube{.radius = 0.24f, .third_scale = center_tube_scale}); },
        mk1100_cross_tie_flags, [this](Segment const* measured) { return static_cast<double>(spine_weight(measured)); });
}

void VekomaMK700TrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                   TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                   double piece_end, double) const {
    auto const variant = style_id == TrackStyleId::vekoma_mk711;
    auto const radius = variant ? 0.056f : 0.0635f;
    auto const current_slot = context->current_slot;
    auto const at_first_slot = current_slot == 1;
    auto const previous_flags = at_first_slot && context->previous_slot == 0 ? TubeFlag::spine | TubeFlag::start_cap : TubeFlag::spine;
    auto const center_flags = at_first_slot && context->next_slot == 0 ? previous_flags | TubeFlag::end_cap : previous_flags;
    auto const unvaried_cross_tie_flags = at_first_slot ? mk700_center_cross_tie_flags : mk700_cross_tie_flags;
    auto const cross_tie_flags = variant ? mk700_variant_cross_tie_flags : unvaried_cross_tie_flags;
    CustomMK700TrackTieParams cross_tie_params;
    cross_tie_params.variant = variant;
    build_tube_segment_meshes(
        job_state, table, segment, context, piece_length, piece_start, piece_end, radius,
        [this, at_first_slot, center_flags]() -> std::optional<CenterTube> {
            if (!at_first_slot) {
                return std::nullopt;
            }
            return CenterTube{.radius = center_tube_radius, .third_scale = center_tube_height, .flags = center_flags};
        },
        cross_tie_flags,
        [](Segment const* measured) { return static_cast<double>(static_cast<float>(measured->tie_spacing_factor() * 0x1.ccccccp-1)); },
        &cross_tie_params);
}

void VekomaMK1300TrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    auto* const builder = context->builder;
    auto const flipped = core.inverted;
    if (flipped) {
        engine::Matrix4x3rm<float> rotation;
        rotation.set_rotation_around_z(engine::radians(180.0f));
        builder->push_matrix();
        builder->multiply(rotation);
    }
    auto const flange_parameters = BoltFlangeParameters{.start_angle = engine::radians(90.0f),
                                                        .bolt_size = 0.0f,
                                                        .diameter_override = MK1300_FLANGE_DIAMETER,
                                                        .reversed = false,
                                                        .adds_wedge_heads = false,
                                                        .places_bolts = true,
                                                        .skips_plate = false,
                                                        .sinks_into_tube = false,
                                                        .low_render_layer = false,
                                                        .overrides_diameter = false};
    ModelPlacementParameters const parameters;
    if (context->at_piece_start) {
        if (!context->open_start) {
            auto* const material = context->output->main_material();
            mutable_context->place_nut_flange(MK1300_FLANGE_COUNT, material, &flange_parameters, 0.0f, MK1300_FLANGE_HEIGHT, 0.0f,
                                              MK1300_FLANGE_RADIUS, MK1300_FLANGE_INNER_RADIUS);
            engine::FilePath const path("mk1300_tie_start_best.lwo");
            place_model(context, &path, &parameters);
        }
    } else if (context->at_piece_end) {
        if (!context->open_end) {
            auto* const material = context->output->main_material();
            mutable_context->place_bolt_flange(MK1300_FLANGE_COUNT, material, &flange_parameters, 0.0f, MK1300_FLANGE_HEIGHT, 0.0f,
                                               MK1300_FLANGE_RADIUS, MK1300_FLANGE_INNER_RADIUS);
            engine::FilePath const path("mk1300_tie_end_best.lwo");
            place_model(context, &path, &parameters);
        }
    } else {
        engine::FilePath const path("mk1300_tie_best.lwo");
        place_model(context, &path, &parameters);
    }
    if (flipped) {
        builder->pop_matrix();
    }
}

void VekomaMK906TrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    auto* const builder = context->builder;
    auto const ends_with_bolts = context->at_piece_end && !context->open_end;
    auto const starts_with_bolts = context->at_piece_start && !context->open_start;
    auto const flipped = core.inverted;
    if (flipped) {
        engine::Matrix4x3rm<float> rotation;
        rotation.set_rotation_around_z(engine::radians(180.0f));
        builder->push_matrix();
        builder->multiply(rotation);
    }
    auto const flange_parameters = BoltFlangeParameters{.start_angle = engine::radians(90.0f),
                                                        .bolt_size = 0.0f,
                                                        .diameter_override = MK1300_FLANGE_DIAMETER,
                                                        .reversed = false,
                                                        .adds_wedge_heads = false,
                                                        .places_bolts = true,
                                                        .skips_plate = true,
                                                        .sinks_into_tube = true,
                                                        .low_render_layer = false,
                                                        .overrides_diameter = false};
    if (context->at_piece_start) {
        if (!context->open_start) {
            {
                ModelPlacementParameters parameters;
                parameters.places_bolts = starts_with_bolts;
                engine::FilePath const path("base:data/coasterstyles/vek_mk900_stc_track/tie_start_best.lwo");
                place_model(context, &path, &parameters);
            }
            auto* const material = context->output->main_material();
            mutable_context->place_nut_flange(MK906_FLANGE_COUNT, material, &flange_parameters, 0.0f, MK906_FLANGE_HEIGHT, MK906_FLANGE_RISE,
                                              MK906_FLANGE_RADIUS, MK906_FLANGE_INNER_RADIUS);
        }
    } else if (context->at_piece_end) {
        if (!context->open_end) {
            {
                ModelPlacementParameters parameters;
                parameters.places_bolts = ends_with_bolts;
                parameters.first_bolt_option = true;
                parameters.rotated_half_turn = true;
                engine::FilePath const path("base:data/coasterstyles/vek_mk900_stc_track/tie_start_best.lwo");
                place_model(context, &path, &parameters);
            }
            auto* const material = context->output->main_material();
            mutable_context->place_bolt_flange(MK906_FLANGE_COUNT, material, &flange_parameters, 0.0f, MK906_FLANGE_HEIGHT, MK906_FLANGE_RISE,
                                               MK906_FLANGE_RADIUS, MK906_FLANGE_INNER_RADIUS);
        }
    } else {
        ModelPlacementParameters const parameters;
        {
            engine::FilePath const path("base:data/coasterstyles/vek_mk900_stc_track/tie_best.lwo");
            place_model(context, &path, &parameters);
        }
        engine::FilePath const path("base:data/coasterstyles/vek_mk900_stc_track/tie_beam_best.lwo");
        place_model(context, &path, &parameters);
    }
    if (flipped) {
        builder->pop_matrix();
    }
}

void VekomaMK1100OldTrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    auto* const builder = context->builder;
    auto const ends_with_bolts = context->at_piece_end && !context->open_end;
    auto const starts_with_bolts = context->at_piece_start && !context->open_start;
    auto const flipped = core.inverted;
    if (flipped) {
        engine::Matrix4x3rm<float> rotation;
        rotation.set_rotation_around_z(engine::radians(180.0f));
        builder->push_matrix();
        builder->multiply(rotation);
    }
    auto const flange_parameters = BoltFlangeParameters{.start_angle = engine::radians(90.0f),
                                                        .bolt_size = 0.0f,
                                                        .diameter_override = MK1300_FLANGE_DIAMETER,
                                                        .reversed = false,
                                                        .adds_wedge_heads = false,
                                                        .places_bolts = true,
                                                        .skips_plate = false,
                                                        .sinks_into_tube = false,
                                                        .low_render_layer = false,
                                                        .overrides_diameter = false};
    if (context->at_piece_start) {
        if (!context->open_start) {
            {
                ModelPlacementParameters parameters;
                parameters.places_bolts = starts_with_bolts;
                engine::FilePath const path("mk1100_tie_start_best.lwo");
                place_model(context, &path, &parameters);
            }
            auto* const material = context->output->tie_material();
            mutable_context->place_nut_flange(MK1100_FLANGE_COUNT, material, &flange_parameters, 0.0f, MK1100_FLANGE_HEIGHT, 0.0f,
                                              MK1100_FLANGE_RADIUS, MK1100_FLANGE_INNER_RADIUS);
        }
    } else if (context->at_piece_end) {
        if (!context->open_end) {
            {
                ModelPlacementParameters parameters;
                parameters.places_bolts = ends_with_bolts;
                engine::FilePath const path("mk1100_tie_end_best.lwo");
                place_model(context, &path, &parameters);
            }
            auto* const material = context->output->tie_material();
            mutable_context->place_bolt_flange(MK1100_FLANGE_COUNT, material, &flange_parameters, 0.0f, MK1100_FLANGE_HEIGHT, 0.0f,
                                               MK1100_FLANGE_RADIUS, MK1100_FLANGE_INNER_RADIUS);
        }
    } else {
        ModelPlacementParameters const parameters;
        engine::FilePath const path("mk1100_tie_best.lwo");
        place_model(context, &path, &parameters);
    }
    if (flipped) {
        builder->pop_matrix();
    }
}

void VekomaMK700TrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    ModelPlacementParameters parameters;
    parameters.places_bolts = true;
    auto const wide_spine = static_cast<CustomMK700TrackTieParams const*>(context->options)->variant;
    auto const starts_range = context->at_piece_start;
    auto const ends_range = context->at_piece_end;
    auto const current_slot = context->current_slot;
    if (current_slot == 1) {
        if (!wide_spine) {
            if (context->at_piece_start || context->at_piece_end) {
                return;
            }
            if ((context->step_index & 1) != 0) {
                engine::FilePath const path("junior_enh_tie_best.lwo");
                place_model(context, &path, &parameters);
                return;
            }
            engine::FilePath const path("junior_simple_tie_best.lwo");
            place_model(context, &path, &parameters);
            return;
        }
        auto const flange_parameters = BoltFlangeParameters{.start_angle = engine::radians(90.0f),
                                                            .bolt_size = 0.0f,
                                                            .diameter_override = MK1300_FLANGE_DIAMETER,
                                                            .reversed = false,
                                                            .adds_wedge_heads = false,
                                                            .places_bolts = true,
                                                            .skips_plate = false,
                                                            .sinks_into_tube = false,
                                                            .low_render_layer = false,
                                                            .overrides_diameter = false};
        if (starts_range) {
            {
                engine::FilePath const path("base:data/coasterstyles/vek_mk711/mk711_w_spine_tie_start_best.lwo");
                place_model(context, &path, &parameters);
            }
            auto const flange_height = center_tube_height;
            auto const flange_inner_radius = center_tube_radius;
            auto* const material = context->output->main_material();
            mutable_context->place_nut_flange(MK700_FLANGE_COUNT, material, &flange_parameters, 0.0f, flange_height, 0.0f,
                                              flange_inner_radius * MK700_FLANGE_RADIUS_FACTOR, flange_inner_radius);
            return;
        }
        if (ends_range) {
            {
                engine::FilePath const path("base:data/coasterstyles/vek_mk711/mk711_w_spine_tie_end_best.lwo");
                place_model(context, &path, &parameters);
            }
            auto const flange_height = center_tube_height;
            auto const flange_inner_radius = center_tube_radius;
            auto* const material = context->output->main_material();
            mutable_context->place_bolt_flange(MK700_FLANGE_COUNT, material, &flange_parameters, 0.0f, flange_height, 0.0f,
                                               flange_inner_radius * MK700_FLANGE_RADIUS_FACTOR, flange_inner_radius);
            return;
        }
        engine::FilePath const path("base:data/coasterstyles/vek_mk711/mk711_w_spine_tie_best.lwo");
        place_model(context, &path, &parameters);
        return;
    }
    if (wide_spine) {
        auto const places_tie = starts_range ? context->previous_slot == current_slot : !ends_range;
        if (!places_tie) {
            return;
        }
    } else if (context->at_piece_start || context->at_piece_end) {
        return;
    }
    engine::FilePath const path("junior_simple_tie_best.lwo");
    place_model(context, &path, &parameters);
}

void VekomaMK900TrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    auto* const builder = context->builder;
    auto const ends_with_bolts = context->at_piece_end && !context->open_end;
    auto const starts_with_bolts = context->at_piece_start && !context->open_start;
    auto const flipped = core.inverted;
    if (flipped) {
        engine::Matrix4x3rm<float> rotation;
        rotation.set_rotation_around_z(engine::radians(180.0f));
        builder->push_matrix();
        builder->multiply(rotation);
    }
    auto const station_style = style_id == TrackStyleId::vekoma_mk911 || style_id == TrackStyleId::vekoma_mk913;
    auto const flange_parameters = [&](bool skips_plate) {
        return BoltFlangeParameters{.start_angle = engine::radians(90.0f),
                                    .bolt_size = 0.0f,
                                    .diameter_override = MK1300_FLANGE_DIAMETER,
                                    .reversed = false,
                                    .adds_wedge_heads = false,
                                    .places_bolts = true,
                                    .skips_plate = skips_plate,
                                    .sinks_into_tube = skips_plate,
                                    .low_render_layer = false,
                                    .overrides_diameter = false};
    };
    if (context->at_piece_start) {
        if (!context->open_start) {
            if (station_style) {
                {
                    ModelPlacementParameters parameters;
                    parameters.places_bolts = starts_with_bolts;
                    engine::FilePath const path("base:data/coasterstyles/vek_trackstyles/mk911_tie_start_best.lwo");
                    place_model(context, &path, &parameters);
                }
                auto const parameters = flange_parameters(1);
                auto* const material = context->output->main_material();
                mutable_context->place_nut_flange(MK900_FLANGE_COUNT, material, &parameters, 0.0f, MK900_FLANGE_HEIGHT, MK900_FLANGE_RISE,
                                                  MK900_START_FLANGE_RADIUS, MK900_FLANGE_INNER_RADIUS);
            } else {
                auto* const material = context->output->main_material();
                auto const parameters = flange_parameters(0);
                mutable_context->place_nut_flange(MK900_FLANGE_COUNT, material, &parameters, 0.0f, MK900_FLANGE_HEIGHT, 0.0f,
                                                  MK900_START_FLANGE_RADIUS, MK900_FLANGE_INNER_RADIUS);
            }
        }
    } else if (context->at_piece_end) {
        if (!context->open_end) {
            if (station_style) {
                {
                    ModelPlacementParameters parameters;
                    parameters.places_bolts = ends_with_bolts;
                    parameters.first_bolt_option = true;
                    parameters.rotated_half_turn = true;
                    engine::FilePath const path("base:data/coasterstyles/vek_trackstyles/mk911_tie_start_best.lwo");
                    place_model(context, &path, &parameters);
                }
                auto const parameters = flange_parameters(1);
                auto* const material = context->output->main_material();
                mutable_context->place_bolt_flange(MK900_FLANGE_COUNT, material, &parameters, 0.0f, MK900_FLANGE_HEIGHT, MK900_FLANGE_RISE,
                                                   MK900_END_FLANGE_RADIUS, MK900_FLANGE_INNER_RADIUS);
            } else {
                auto* const material = context->output->main_material();
                auto const parameters = flange_parameters(0);
                mutable_context->place_bolt_flange(MK900_FLANGE_COUNT, material, &parameters, 0.0f, MK900_FLANGE_HEIGHT, 0.0f,
                                                   MK900_END_FLANGE_RADIUS, MK900_FLANGE_INNER_RADIUS);
            }
        }
    } else {
        ModelPlacementParameters const parameters;
        if (station_style) {
            engine::FilePath const path("mk911_tie_best.lwo");
            place_model(context, &path, &parameters);
        } else if (context->level < TrackMeshLevel::medium) {
            engine::FilePath const path("mk900_tie_best.lwo");
            place_model(context, &path, &parameters);
        } else if (context->level == TrackMeshLevel::medium) {
            engine::FilePath const path("mk900_tie_normal.lwo");
            place_model(context, &path, &parameters);
        } else {
            engine::FilePath const path("mk900_tie_poor.lwo");
            place_model(context, &path, &parameters);
        }
    }
    if (flipped) {
        builder->pop_matrix();
    }
}

}
