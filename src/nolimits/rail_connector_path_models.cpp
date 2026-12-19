#include "nolimits/rail_connector_path_models.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/template_collision.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/final_render_create_rasc_input.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/final_render_support_tube.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/track_segment_build.hpp"
#include "nolimits/material_cache.hpp"
#include "nolimits/rail_connector_model.hpp"
#include "engine/file_path.hpp"

#include <cmath>
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {


void recompute_shape_xtrain_two_pipe_connector(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/maurer_xtrain_track/xtrain_2pipe_connector_best.3DS");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_junior_rail_connector(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/vek_junior/junior_railcon1.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_mack_launch_tie_support(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/mack_launch/macklaunch_tie_support.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_maurer_spinning_rasc(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/maurer_trackstyles/maurer_spinning_rasc.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_zamperla_spinning_rasc(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/zamperla_trackstyles/zamperla_spinning_rasc.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_zamperla_junior_two_pipe_support(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/zamperla_trackstyles/zamjr_supportcon_2pipe.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_motogp_rail_connector(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/zamperla_trackstyles/motogprailcon1.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_zamperla_two_tube_tie(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/zamperla_trackstyles/tie_1300_2tube_rasc.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_gerstlauer_1200_two_tube(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coaster/rascs/gerst_1200_2t.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_gerstlauer_modern_two_tube_bevel(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/gerst_track_1200_modern/rasc_2_tube_with_bevel.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_gerstlauer_modern_three_tube_bevel(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/gerst_track_1200_modern/rasc_3_tube_with_bevel.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_gerstlauer_iic_two_tube(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/gerst_iic/rasc_2t.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_gerstlauer_ac_two_tube(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/gerst_ac/rasc_2t.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_gerstlauer_800_two_tube(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/gerstlauer/rasc_gerst_800_2t.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_rollbob_tie_valley(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/mi_rollbob/tie_rasc_tal.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_rollbob_tie_mountain(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/mi_rollbob/tie_rasc_berg.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_int_900_two_tube(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coaster/rascs/int_900_2t.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->connector_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_int_900_two_tube_second(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coaster/rascs/int_900_2t.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->connector_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_schwarz_900_two_tube(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coaster/rascs/schwarz_900_2t.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_gerstlauer_1200_three_tube(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coaster/rascs/gerst_1200_3t.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_gerstlauer_800_three_tube(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/gerstlauer/rasc_gerst_800_3t.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_gerstlauer_iic_three_tube(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/gerst_iic/rasc.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_gerstlauer_ac_three_tube(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/gerst_ac/rasc_3t.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_zierer_tc1200_two_tube(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/zierer/tc1200/rasc1200_2tube.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_zierer_fc700_two_tube(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/zierer/fc700/rasc_2tube.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_zierer_esc900_two_tube(RecomputeShapeNoCaptures const&, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coasterstyles/zierer/esc900/rasc_2tube.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_suspended_horizontal(RecomputeShapeMatrix const& captures, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coaster/rascs/suspended_horz.lwo");
    input->build_rail_connector_scaled_model(context, &captures.matrix, &path, 1.0f);
}

void recompute_shape_suspended_horizontal_second(RecomputeShapeMatrix const& captures, engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path("base:data/coaster/rascs/suspended_horz.lwo");
    input->build_rail_connector_scaled_model(context, &captures.matrix, &path, 1.0f);
}

void recompute_shape_sized_tube(RecomputeShapeValuesAndMatrix const& captures, engine::JobState* context, FinalRenderCreateRascInput* input) {
    input->build_rail_connector_sized_tube(context, &captures.matrix, captures.tube_width, captures.tube_length,
                                    captures.tube_height);
}

void recompute_shape_special_four_dimensional_connector(RecomputeShapeMatrixCaptures const& captures, engine::JobState* context,
                                                        FinalRenderCreateRascInput* input) {
    engine::FilePath path;
    if (captures.special_connector) {
        engine::FilePath text("base:data/coaster/rascs/4dcon_special.lwo");
        path.assign_moved(text);
    } else if (captures.double_connector) {
        engine::FilePath text("base:data/coaster/rascs/4dcon_double.lwo");
        path.assign_moved(text);
    } else {
        engine::FilePath text("base:data/coaster/rascs/4dcon_single.lwo");
        path.assign_moved(text);
    }
    input->build_rail_connector_tube_pair(context, &captures.matrix, &path, 0.58f, 0.22f);
}

void recompute_shape_four_dimensional_connector_with_values(RecomputeShapeMatrixCaptures const& captures, engine::JobState* context,
                                                            FinalRenderCreateRascInput* input) {
    engine::FilePath path;
    if (captures.special_connector) {
        engine::FilePath text("base:data/coaster/rascs/4dcon_special.lwo");
        path.assign_moved(text);
    } else if (captures.double_connector) {
        engine::FilePath text("base:data/coaster/rascs/4dcon_double.lwo");
        path.assign_moved(text);
    } else {
        engine::FilePath text("base:data/coaster/rascs/4dcon_single.lwo");
        path.assign_moved(text);
    }
    input->build_rail_connector_tube_pair(context, &captures.matrix, &path, captures.tube_width, captures.tube_height);
    if (!captures.trailing_flag) {
        return;
    }
    engine::FilePath lift_path("base:data/coasterstyles/corkscrew/rasc_arrow_tt_lift.lwo");
    build_rail_connector_model(context, input->builder, input->target, input->table, &lift_path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
}

void recompute_shape_double_or_single_four_dimensional_connector(RecomputeShapeFlagAndMatrix const& captures,
                                                                 engine::JobState* context, FinalRenderCreateRascInput* input) {
    engine::FilePath path;
    if (captures.double_connector) {
        engine::FilePath text("base:data/coaster/rascs/4dcon_double.lwo");
        path.assign_moved(text);
    } else {
        engine::FilePath text("base:data/coaster/rascs/4dcon_single.lwo");
        path.assign_moved(text);
    }
    input->build_rail_connector_tube_pair(context, &captures.matrix, &path, 0.58f, 0.22f);
}

namespace {

using Matrix = engine::Matrix4x3rm<float>;
using Vector3 = engine::Vector3<float>;

enum class FlangeMaterial {
    cached_main,
    tie,
};

struct FlangeShape {
    float offset;
    float radius;
    float inner_radius;
    std::int32_t count;
};

constexpr auto MAIN_MATERIAL_NAME = "AUTOMAIN";
constexpr std::int32_t FLANGE_SEGMENTS = 12;
constexpr float FLANGE_DIAMETER = 0.1f;
constexpr BoxBeamOption beam_box_options = BoxBeamOption::chamfered;

Vector3 planar_point(float x, float y) {
    return {.x = x, .y = y, .z = 0.0f};
}

Vector3 connector_point(Matrix const& frame, float x, float y) {
    return transformed_point(frame, planar_point(x, y));
}

void place_flanges(engine::JobState* context, FinalRenderCreateRascInput* input, Matrix const& source_frame, FlangeShape const& shape,
                   FlangeMaterial bolt_material) {
    auto* const builder = input->builder;
    builder->push_matrix();
    auto frame = source_frame;
    frame.rotate_locally_around_x(engine::radians(-90.0f));
    frame.translate_locally(0.0f, 0.0f, shape.offset);
    builder->multiply(frame);
    BoltFlangeParameters const parameters = {
        .start_angle = engine::radians(90.0f),
        .bolt_size = 0.0f,
        .diameter_override = FLANGE_DIAMETER,
        .reversed = false,
        .adds_wedge_heads = false,
        .places_bolts = input->near_detail,
        .skips_plate = false,
        .sinks_into_tube = false,
        .low_render_layer = true,
        .overrides_diameter = false,
    };
    auto* const style = input->table;
    if (bolt_material == FlangeMaterial::cached_main) {
        std::uint16_t const flags = 0;
        auto const material = input->table->cached_named_material(MAIN_MATERIAL_NAME, &flags);
        place_bolt_flange(context, builder, input->target, style, FLANGE_SEGMENTS, shape.count, material.get(), &parameters, 0.0f, 0.0f, 0.0f,
                          shape.radius, shape.inner_radius, input->sky_light_factor);
    } else {
        place_bolt_flange(context, builder, input->target, style, FLANGE_SEGMENTS, shape.count, input->tie_material.get(), &parameters, 0.0f, 0.0f, 0.0f,
                          shape.radius, shape.inner_radius, input->sky_light_factor);
    }
    place_nut_flange(context, builder, input->target, style, FLANGE_SEGMENTS, shape.count, input->support_material.get(), &parameters, 0.0f, 0.0f, 0.0f,
                     shape.radius, shape.inner_radius, input->sky_light_factor);
    builder->pop_matrix();
}

}

void FinalRenderCreateRascInput::add_connector_tube(engine::RefObject* material, std::int32_t segments, std::uint32_t options, Vector3 const& from, Vector3 const& to,
                                                      float radius) {
    Vector3 const zero = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    builder->add_tube(material, segments, options, from, to, radius, false, zero, false, zero);
}

void FinalRenderCreateRascInput::add_cached_main_tube(Vector3 const& from, Vector3 const& to, float radius) {
    std::uint16_t const flags = 0;
    auto const material = table->cached_named_material(MAIN_MATERIAL_NAME, &flags);
    add_connector_tube(material.get(), FLANGE_SEGMENTS, 5, from, to, radius);
}

void FinalRenderCreateRascInput::build_model_from_input(engine::JobState* context, char const* path_text, Matrix const* frame) {
    engine::FilePath path(path_text);
    build_rail_connector_model(context, builder, target, table, &path, frame, sky_light_factor, near_detail,
                               unpainted_metal);
}

void FinalRenderCreateRascInput::recompute_int_900_flanged_tubes(engine::JobState* context, char const* text, float second_point_y, float minimum_radius, float offset,
                                                                   std::int32_t flange_count) {
    build_model_from_input(context, text, &connector_frame);
    auto const first = connector_point(connector_frame, 0.0f, -0.06f);
    auto const second = connector_point(connector_frame, 0.0f, second_point_y);
    add_connector_tube(tie_material.get(), FLANGE_SEGMENTS, 5, first, second, minimum_radius);
    auto radius = minimum_radius;
    if (main_beam->beam != nullptr) {
        auto const factor = !main_beam->rectangular ? 0.5f : 0.6f;
        radius = std::fmax(main_beam->size * factor, minimum_radius);
    }
    place_flanges(context, this, connector_frame,
                  {.offset = offset, .radius = radius + 0.1016f, .inner_radius = radius, .count = flange_count},
                  FlangeMaterial::tie);
}

void recompute_shape_vekoma_mk1100_flange_connector(RecomputeShapeFloatAndFlag const& captures, engine::JobState* context,
                                                    FinalRenderCreateRascInput* input) {
    engine::FilePath path;
    if (captures.thick != 0) {
        engine::FilePath text("base:data/coasterstyles/vek_mk1101_v2_track/mk1100_thick_rasc.lwo");
        path.assign_moved(text);
    } else {
        engine::FilePath text("base:data/coasterstyles/vek_mk1101_v2_track/mk1100_rasc.lwo");
        path.assign_moved(text);
    }
    build_rail_connector_model(context, input->builder, input->target, input->table, &path, &input->track_frame, input->sky_light_factor,
                               input->near_detail,
                               input->unpainted_metal);
    place_flanges(context, input, input->connector_frame,
                  {.offset = captures.value, .radius = 0.3429f, .inner_radius = 0.254f, .count = 12},
                  FlangeMaterial::cached_main);
}

void recompute_shape_vekoma_mk1100_cbeam_connector(RecomputeShapeNoCaptures const&, engine::JobState* context,
                                                   FinalRenderCreateRascInput* input) {
    input->build_model_from_input(context, "base:data/coasterstyles/vek_mk1101_v2_track/mk1100_cbeam_rasc.lwo", &input->track_frame);
    auto const first = connector_point(input->track_frame, 0.55f, -1.2f);
    auto const second = connector_point(input->track_frame, -0.55f, -1.2f);
    input->add_connector_tube(input->support_material.get(), 0x10, 0xd, first, second, 0.21f);
}

void recompute_shape_vekoma_minetrain_cbeam_connector(RecomputeShapeNoCaptures const&, engine::JobState* context,
                                                      FinalRenderCreateRascInput* input) {
    input->build_model_from_input(context, "base:data/coasterstyles/vek_minetrain/minetrain_rasc_cbeam.lwo", &input->track_frame);
    auto const first = connector_point(input->track_frame, 0.54f, -1.05f);
    auto const second = connector_point(input->track_frame, -0.54f, -1.05f);
    input->add_connector_tube(input->support_material.get(), 0x10, 0xd, first, second, 0.2042f);
}

void recompute_shape_flanged_tube_connector(RecomputeShapeNoCaptures const&, engine::JobState* context,
                                            FinalRenderCreateRascInput* input) {
    auto const first = connector_point(input->connector_frame, 0.0f, -0.45f);
    auto const second = connector_point(input->connector_frame, 0.0f, -0.8f);
    input->add_cached_main_tube(first, second, 0.2032f);
    place_flanges(context, input, input->connector_frame,
                  {.offset = -0.8f, .radius = 0.2667f, .inner_radius = 0.2032f, .count = 12},
                  FlangeMaterial::cached_main);
}

void recompute_shape_four_tube_flanged_connector(RecomputeShapeNoCaptures const&, engine::JobState* context,
                                                 FinalRenderCreateRascInput* input) {
    auto const& frame = input->connector_frame;
    input->add_connector_tube(input->tie_material.get(), FLANGE_SEGMENTS, 1, connector_point(frame, -0.5f, 0.0f),
                       connector_point(frame, 0.5f, 0.0f), 0.056f);
    auto const thin_radius = 0.042f;
    input->add_connector_tube(input->tie_material.get(), FLANGE_SEGMENTS, 1, connector_point(frame, -0.39f, 0.0f),
                       connector_point(frame, 0.0f, -0.87f), thin_radius);
    input->add_connector_tube(input->tie_material.get(), FLANGE_SEGMENTS, 1, connector_point(frame, 0.39f, 0.0f),
                       connector_point(frame, 0.0f, -0.87f), thin_radius);
    auto const rail_radius = 0.2032f;
    input->add_connector_tube(input->tie_material.get(), FLANGE_SEGMENTS, 5, connector_point(frame, 0.0f, -0.85f),
                       connector_point(frame, 0.0f, -1.02f), rail_radius);
    place_flanges(context, input, frame,
                  {.offset = -1.02f, .radius = 0.254f, .inner_radius = rail_radius, .count = 0x14},
                  FlangeMaterial::tie);
}

void recompute_shape_int_900_three_tube_flanged_connector(RecomputeShapeNoCaptures const&, engine::JobState* context,
                                                          FinalRenderCreateRascInput* input) {
    input->recompute_int_900_flanged_tubes(context, "base:data/coaster/rascs/int_900_3t.lwo", -0.98f, 0.2032f, -0.98f, 12);
}

void recompute_shape_int_900_four_tube_flanged_connector(RecomputeShapeNoCaptures const&, engine::JobState* context,
                                                         FinalRenderCreateRascInput* input) {
    input->recompute_int_900_flanged_tubes(context, "base:data/coaster/rascs/int_900_4t.lwo", -1.08f, 0.3048f, -1.08f, 0x14);
}

void recompute_shape_bts_spike_dragster_flanged_connector(RecomputeShapeNoCaptures const&, engine::JobState* context,
                                                          FinalRenderCreateRascInput* input) {
    input->build_model_from_input(context, "base:data/coasterstyles/bts_spike_dragster/rasc.lwo", &input->connector_frame);
    auto const first = connector_point(input->connector_frame, 0.0f, -0.52f);
    auto const second = connector_point(input->connector_frame, 0.0f, -0.9f);
    input->add_cached_main_tube(first, second, 0.1016f);
    place_flanges(context, input, input->connector_frame,
                  {.offset = -0.9f, .radius = 0.2032f, .inner_radius = 0.1016f, .count = 12},
                  FlangeMaterial::cached_main);
}

void recompute_shape_bts_spike_vertical_double_tube_connector(RecomputeShapeNoCaptures const&, engine::JobState* context,
                                                              FinalRenderCreateRascInput* input) {
    input->build_model_from_input(context, "base:data/coasterstyles/bts_spike_vertical/rasc.lwo", &input->connector_frame);
    auto const first = connector_point(input->connector_frame, 0.0f, -0.1f);
    auto const second = connector_point(input->connector_frame, 0.0f, -1.0f);
    input->add_connector_tube(input->support_material.get(), FLANGE_SEGMENTS, 1, first, second, 0.202692f);
    auto const third = connector_point(input->connector_frame, -0.25f, -1.0f);
    auto const fourth = connector_point(input->connector_frame, 0.25f, -1.0f);
    input->add_connector_tube(input->support_material.get(), FLANGE_SEGMENTS, 0xd, third, fourth, 0.2032f);
}

void recompute_shape_zierer_tc1200_three_tube_connector(RecomputeShapeNoCaptures const&, engine::JobState* context,
                                                        FinalRenderCreateRascInput* input) {
    input->build_model_from_input(context, "base:data/coasterstyles/zierer/tc1200/rasc1200_3tube.lwo", &input->track_frame);
    auto const first = connector_point(input->track_frame, 0.0f, -0.14f);
    auto const second = connector_point(input->track_frame, 0.0f, -1.2f);
    auto const tube_radius = 0.2f;
    input->add_connector_tube(input->tie_material.get(), 0x10, 5, first, second, tube_radius);
    place_flanges(context, input, input->track_frame,
                  {.offset = -1.2f, .radius = 0.3016f, .inner_radius = tube_radius, .count = 12}, FlangeMaterial::tie);
    auto* const builder = input->builder;
    builder->push_matrix();
    builder->multiply(input->track_frame);
    auto const width = 0.17f;
    auto const height = 0.08f;
    auto const start_up = planar_point(0.0f, 1.0f);
    input->builder->add_box_beam(input->tie_material.get(), beam_box_options, planar_point(-0.4f, -0.14f), planar_point(-0.16f, -0.45f), width,
                                 height, 0.0f, true, start_up, true, planar_point(-1.0f, 0.0f));
    input->builder->add_box_beam(input->tie_material.get(), beam_box_options, planar_point(0.4f, -0.14f), planar_point(0.16f, -0.45f), width,
                                 height, 0.0f, true, start_up, true, planar_point(1.0f, 0.0f));
    builder->pop_matrix();
}

void recompute_shape_zierer_tube_box_connector(RecomputeShapeNoCaptures const&, engine::JobState* context,
                                               FinalRenderCreateRascInput* input) {
    auto const first = connector_point(input->track_frame, 0.0f, -0.05f);
    auto const second = connector_point(input->track_frame, 0.0f, -1.0f);
    auto const tube_radius = 0.2f;
    input->add_connector_tube(input->tie_material.get(), 0x10, 5, first, second, tube_radius);
    place_flanges(context, input, input->track_frame,
                  {.offset = -1.0f, .radius = 0.3016f, .inner_radius = tube_radius, .count = 12}, FlangeMaterial::tie);
    auto* const builder = input->builder;
    builder->push_matrix();
    builder->multiply(input->track_frame);
    auto const width = 0.14f;
    auto const height = 0.08f;
    auto const start_up = planar_point(0.0f, 1.0f);
    input->builder->add_box_beam(input->tie_material.get(), beam_box_options, planar_point(-0.33f, -0.05f), planar_point(-0.16f, -0.32f), width,
                                 height, 0.0f, true, start_up, true, planar_point(-1.0f, 0.0f));
    input->builder->add_box_beam(input->tie_material.get(), beam_box_options, planar_point(0.33f, -0.05f), planar_point(0.16f, -0.32f), width,
                                 height, 0.0f, true, start_up, true, planar_point(1.0f, 0.0f));
    Vector3 const zero = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    input->builder->add_box_beam(input->tie_material.get(), beam_box_options, planar_point(-0.45f, 0.0f), planar_point(0.45f, 0.0f),
                                 0.16f, FLANGE_DIAMETER, 0.0f, false, zero, false, zero);
    builder->pop_matrix();
}

namespace {

constexpr std::uint32_t tie_settings_extra_options = 0xc;
constexpr std::uint32_t TIE_BOLT_RENDER_LAYERS = 0x1000;

std::shared_ptr<CreationMeshTemplate> load_tie_model(engine::JobState* context, char const* path_text,
                                                      std::int32_t const& options, Vector3 const& texture_size) {
    auto* const cache = scene_object_cache_instance.get();
    engine::FilePath path(path_text);
    return cache->load_cached_model(context, &path, &options, &texture_size);
}

}

void FinalRenderCreateRascInput::place_tie_instance(engine::JobState* context, CreationMeshTemplate const* model, Matrix const& matrix) {
    builder->push_matrix();
    builder->multiply(matrix);
    model->append_model_to_builder(builder,
                                   {.scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f},
                                    .offset_position = {.x = matrix.rows[0][3], .y = matrix.rows[1][3], .z = matrix.rows[2][3]},
                                    .randomizes_offset = true},
                                   nullptr);
    if (near_detail && model->collision != nullptr) {
        auto const frame = builder->current_matrix();
        BoltPlacementOptions const bolt_options;
        Vector3 const unit_scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
        target->place_bolt_instances(&model->collision->nodes, context, table, &TIE_BOLT_RENDER_LAYERS, &frame, &bolt_options, &unit_scale,
                                     sky_light_factor, 1.0f);
    }
    builder->pop_matrix();
}

void recompute_shape_ironhorse_tie_connector(RecomputeShapeFourMatrices const& captures, engine::JobState* context,
                                             FinalRenderCreateRascInput* input) {
    auto const& matrices = captures.matrices;
    auto const* const settings = static_cast<CoasterStyleSettings const*>(input->coaster_style_settings);
    auto const base_options = static_cast<std::int32_t>(input->type);
    std::int32_t const options = !settings->no_paint ? base_options : base_options | static_cast<std::int32_t>(tie_settings_extra_options);
    auto const texture_scale = 0.7692308f;
    Vector3 const texture_size = {.x = texture_scale, .y = texture_scale, .z = texture_scale};
    {
        auto const model = load_tie_model(context, "base:data/coasterstyles/rmc/rmc_ties/ironhorse_rasc1_left.lwo", options, texture_size);
        if (model.get() != nullptr) {
            input->place_tie_instance(context, model.get(), matrices[0]);
        }
    }
    {
        auto const model = load_tie_model(context, "base:data/coasterstyles/rmc/rmc_ties/ironhorse_rasc1_right.lwo", options, texture_size);
        if (model.get() != nullptr) {
            input->place_tie_instance(context, model.get(), matrices[1]);
        }
    }
    {
        auto const model = load_tie_model(context, "base:data/coasterstyles/rmc/rmc_ties/ironhorse_rasc2.lwo", options, texture_size);
        if (model.get() != nullptr) {
            input->place_tie_instance(context, model.get(), matrices[2]);
            input->place_tie_instance(context, model.get(), matrices[3]);
        }
    }
    apply_box_texture_mapping(static_cast<engine::MeshBase*>(input->builder->mesh.get()), {});
}

}
