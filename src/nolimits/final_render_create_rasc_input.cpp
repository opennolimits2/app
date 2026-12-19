#include "nolimits/final_render_create_rasc_input.hpp"

#include "engine/file_path.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/final_render_support_tube.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/rail_connector_clamp.hpp"
#include "nolimits/rail_connector_model.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/template_collision.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_segment_build.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
namespace {
using Matrix = engine::Matrix4x3rm<float>;

using Vector3 = engine::Vector3<float>;

constexpr auto MAIN_MATERIAL_NAME = "AUTOMAIN";

constexpr double FRAME_SPACING = 0.6000000238418579;

constexpr double QUARTER_TURN = engine::radians(90.0);

constexpr double EIGHTH_TURN = engine::radians(45.0);

constexpr float WIDE_MINIMUM = 0.85f;

constexpr float DEEP_SIDE = -0.25f;

constexpr float SHALLOW_SIDE = 0.25f;

constexpr std::uint32_t BOLT_RENDER_LAYERS = 0x1000;
}

void FinalRenderCreateRascInput::build_rail_connector_clamp(engine::JobState* context, engine::Matrix4x3rm<float> const* matrix, engine::FilePath* model_path,
                                                              float scale, bool band_m_style, bool tube_spine) {
    auto const band_m_profile_height = tube_spine ? 0.01f : 0.07f;
    auto const profile_height = band_m_style ? band_m_profile_height : 0.04f;
    float outer_inner = 0;
    float outer_outer = 0;
    float inner_inner = 0;
    float inner_outer = 0;
    if (placement->band_m_dive_style) {
        outer_outer = 0.42f;
        outer_inner = 0.41f;
        inner_inner = outer_inner;
        inner_outer = outer_outer;
    } else {
        outer_inner = 0.22999999f;
        outer_outer = 0.24f;
        inner_inner = !placement->band_m_style ? 0.060000002f : outer_inner;
        inner_outer = !placement->band_m_style ? 0.07f : outer_outer;
    }
    auto const* const track = track_host;
    auto const closed_circuit = track->is_closed_circuit();
    auto const placement_position = Vector3{.x = static_cast<float>(placement->position.x), .y = static_cast<float>(placement->position.y),
                                            .z = static_cast<float>(placement->position.z)};
    auto const distance = track->trace_distance(TrackTrace::center, StepCoord{placement->step_coord});
    auto const length_ahead = track->trace_length(TrackTrace::center);
    auto const ahead = advance_track_position(closed_circuit, false, length_ahead, distance, FRAME_SPACING);
    auto const coord_ahead = track->step_coord_from_distance(TrackTrace::center, ahead);
    std::array<Matrix, 3> frames;
    track->frame_at_single_precision(TrackTrace::center, coord_ahead, true, frames[0]);
    track->frame_at_single_precision(TrackTrace::center, StepCoord{placement->step_coord}, true, frames[1]);
    auto const length_behind = track->trace_length(TrackTrace::center);
    auto const behind = advance_track_position(closed_circuit, false, length_behind, distance, -FRAME_SPACING);
    auto const coord_behind = track->step_coord_from_distance(TrackTrace::center, behind);
    track->frame_at_single_precision(TrackTrace::center, coord_behind, true, frames[2]);
    for (auto& frame : frames) {
        place_frame(frame, placement_position, placement->inverted);
    }
    auto material = engine::Material::create();
    material->set_name_text(MAIN_MATERIAL_NAME);
    std::array<Vector3, 24> points;
    points[0] = {.x = -outer_outer, .y = 0.0f, .z = DEEP_SIDE};
    points[1] = {.x = -outer_outer, .y = 0.0f, .z = SHALLOW_SIDE};
    points[2] = {.x = -outer_inner, .y = 0.0f, .z = DEEP_SIDE};
    points[3] = {.x = -outer_inner, .y = 0.0f, .z = SHALLOW_SIDE};
    points[4] = {.x = outer_inner, .y = 0.0f, .z = DEEP_SIDE};
    points[5] = {.x = outer_inner, .y = 0.0f, .z = SHALLOW_SIDE};
    points[6] = {.x = outer_outer, .y = 0.0f, .z = DEEP_SIDE};
    points[7] = {.x = outer_outer, .y = 0.0f, .z = SHALLOW_SIDE};
    points[8] = {.x = -outer_outer, .y = 0.0f, .z = 0.0f};
    points[9] = {.x = -outer_inner, .y = 0.0f, .z = 0.0f};
    points[10] = {.x = outer_inner, .y = 0.0f, .z = 0.0f};
    points[11] = {.x = outer_outer, .y = 0.0f, .z = 0.0f};
    points[12] = {.x = -inner_outer, .y = profile_height, .z = 0.0f};
    points[13] = {.x = -inner_outer, .y = profile_height, .z = 0.0f};
    points[14] = {.x = -inner_outer, .y = profile_height, .z = 0.0f};
    points[15] = {.x = -inner_inner, .y = profile_height, .z = 0.0f};
    points[16] = {.x = -inner_inner, .y = profile_height, .z = 0.0f};
    points[17] = {.x = -inner_inner, .y = profile_height, .z = 0.0f};
    points[18] = {.x = inner_inner, .y = profile_height, .z = 0.0f};
    points[19] = {.x = inner_inner, .y = profile_height, .z = 0.0f};
    points[20] = {.x = inner_inner, .y = profile_height, .z = 0.0f};
    points[21] = {.x = inner_outer, .y = profile_height, .z = 0.0f};
    points[22] = {.x = inner_outer, .y = profile_height, .z = 0.0f};
    points[23] = {.x = inner_outer, .y = profile_height, .z = 0.0f};
    for (std::size_t index = 12; index != points.size(); ++index) {
        points[index] = transformed_point(frames[(index - 12) % 3], points[index]);
    }
    float best_distance = 0;
    float best_angle = 0;
    for (std::int32_t step = 0; step != 100; ++step) {
        auto const angle = static_cast<float>(static_cast<double>(step) * 0x1.015bf9217271ap-4);
        auto rotated = *matrix;
        rotated.rotate_locally_around_y(angle);
        auto const first = transformed_point(rotated, points[0]);
        auto const second = transformed_point(rotated, points[1]);
        auto const third = transformed_point(rotated, points[6]);
        auto const fourth = transformed_point(rotated, points[7]);
        auto const total = engine::squared_distance(first, points[12]) + engine::squared_distance(second, points[14]) + engine::squared_distance(third, points[21]) +
                           engine::squared_distance(fourth, points[23]);
        if (total < best_distance || step == 0) {
            best_distance = total;
            best_angle = angle;
        }
    }
    auto rotated = *matrix;
    rotated.rotate_locally_around_y(best_angle);
    auto folded = static_cast<double>(best_angle) / QUARTER_TURN;
    folded = folded - std::floor(folded);
    folded = folded * QUARTER_TURN;
    auto const mirrored = QUARTER_TURN - folded;
    auto const cosine = static_cast<float>(std::cos(folded > EIGHTH_TURN ? mirrored : folded));
    for (auto& row : rotated.rows) {
        row[0] = row[0] * cosine;
        row[1] = row[1] * cosine;
        row[2] = row[2] * cosine;
    }
    for (std::size_t index = 0; index != 12; ++index) {
        points[index] = transformed_point(rotated, points[index]);
    }
    builder->set_default_material(material.get());
    Vector3 normal;
    engine::triangle_normal(points[13], points[0], points[1], normal);
    builder->normal = normal;
    auto const vertex_0 = builder->add_vertex(points[0]);
    auto const vertex_1 = builder->add_vertex(points[1]);
    auto const vertex_8 = builder->add_vertex(points[8]);
    auto const vertex_12 = builder->add_vertex(points[12]);
    auto const vertex_13 = builder->add_vertex(points[13]);
    auto const vertex_14 = builder->add_vertex(points[14]);
    builder->add_face(vertex_12, vertex_0, vertex_13, nullptr);
    builder->add_face(vertex_13, vertex_0, vertex_8, nullptr);
    builder->add_face(vertex_13, vertex_8, vertex_1, nullptr);
    builder->add_face(vertex_13, vertex_1, vertex_14, nullptr);
    builder->add_flat_quad(points[9], points[2], points[15], points[16], nullptr);
    builder->add_flat_quad(points[3], points[9], points[16], points[17], nullptr);
    builder->add_flat_quad(points[4], points[10], points[19], points[18], nullptr);
    builder->add_flat_quad(points[10], points[5], points[20], points[19], nullptr);
    engine::triangle_normal(points[22], points[7], points[6], normal);
    builder->normal = normal;
    auto const vertex_6 = builder->add_vertex(points[6]);
    auto const vertex_7 = builder->add_vertex(points[7]);
    auto const vertex_11 = builder->add_vertex(points[11]);
    auto const vertex_21 = builder->add_vertex(points[21]);
    auto const vertex_22 = builder->add_vertex(points[22]);
    auto const vertex_23 = builder->add_vertex(points[23]);
    builder->add_face(vertex_21, vertex_22, vertex_6, nullptr);
    builder->add_face(vertex_22, vertex_11, vertex_6, nullptr);
    builder->add_face(vertex_22, vertex_7, vertex_11, nullptr);
    builder->add_face(vertex_22, vertex_23, vertex_7, nullptr);
    builder->add_flat_quad(points[9], points[16], points[19], points[10], nullptr);
    builder->add_flat_quad(points[16], points[9], points[10], points[19], nullptr);
    builder->add_flat_quad(points[1], points[3], points[17], points[14], nullptr);
    builder->add_flat_quad(points[5], points[7], points[23], points[20], nullptr);
    builder->add_flat_quad(points[12], points[15], points[2], points[0], nullptr);
    builder->add_flat_quad(points[18], points[21], points[6], points[4], nullptr);
    builder->set_default_material(nullptr);
    material = {};
    TextureMappingOptions const mapping;
    apply_box_texture_mapping(static_cast<engine::MeshBase*>(builder->mesh.get()), mapping);
    if (model_path->text.empty()) {
        return;
    }
    std::int32_t const options = type;
    auto const model = scene_object_cache_instance->load_cached_model(context, model_path, &options, &mapping.scale);
    if (model.get() == nullptr) {
        return;
    }
    auto const previous_normalizes = builder->normalizes_vectors;
    builder->normalizes_vectors = true;
    float horizontal_scale = 1.0f;
    float vertical_scale = scale;
    float depth_scale = scale;
    if (placement->placement_type == RailConnectorPlacementType::twisted_straight_down) {
        auto const minimum = !placement->band_m_dive_style ? 0.5f : WIDE_MINIMUM;
        auto const beam_size = main_beam->size;
        auto const widened = beam_size < minimum ? minimum : beam_size;
        horizontal_scale = widened + 0.15f;
        vertical_scale = 1.0f;
        depth_scale = horizontal_scale;
    }
    auto scaled = *matrix;
    for (auto& row : scaled.rows) {
        row[0] = horizontal_scale * row[0];
        row[1] = vertical_scale * row[1];
        row[2] = depth_scale * row[2];
    }
    builder->push_matrix();
    builder->multiply(scaled);
    model.get()->append_model_to_builder(builder,
                                         {.scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f},
                                          .offset_position = {.x = matrix->rows[0][3], .y = matrix->rows[1][3], .z = matrix->rows[2][3]},
                                          .randomizes_offset = true},
                                         nullptr);
    builder->pop_matrix();
    if (near_detail && model->collision != nullptr) {
        builder->push_matrix();
        builder->multiply(*matrix);
        auto const frame = builder->current_matrix();
        BoltPlacementOptions const bolt_options;
        Vector3 const bolt_scale = {.x = horizontal_scale, .y = vertical_scale, .z = depth_scale};
        target->place_bolt_instances(&model->collision->nodes, context, table, &BOLT_RENDER_LAYERS, &frame, &bolt_options, &bolt_scale,
                                     sky_light_factor, depth_scale);
        builder->pop_matrix();
    }
    builder->normalizes_vectors = previous_normalizes;
}

void FinalRenderCreateRascInput::build_rail_connector_sized_tube(engine::JobState* context, engine::Matrix4x3rm<float> const* matrix, float tube_width, float tube_length,
                                                                   float tube_height) {
    engine::FilePath path("base:data/coaster/rascs/corkcon0.lwo");
    auto* const track = track_host;
    auto const beam_size = main_beam->size;
    auto const beam_double = static_cast<double>(beam_size);
    auto const half_beam = beam_double * 0.5;
    auto const limited_beam = std::fmin(half_beam, 0.24);
    auto const half_width_double = half_beam > 0.1 ? limited_beam : 0.1;
    auto const distance = track->trace_distance(TrackTrace::center, StepCoord{placement->step_coord});
    auto const length_ahead = track->trace_length(TrackTrace::center);
    auto const half_second = tube_length * 0.5f;
    auto const closed_ahead = track->is_closed_circuit();
    auto const ahead = advance_track_position(closed_ahead, false, length_ahead, distance, static_cast<double>(half_second));
    auto const coord_ahead = track->step_coord_from_distance(TrackTrace::center, ahead);
    std::array<Matrix, 2> frames;
    track->frame_at_single_precision(TrackTrace::center, coord_ahead, true, frames[0]);
    auto const length_behind = track->trace_length(TrackTrace::center);
    auto const closed_behind = track->is_closed_circuit();
    auto const behind = advance_track_position(closed_behind, false, length_behind, distance, static_cast<double>(-half_second));
    auto const coord_behind = track->step_coord_from_distance(TrackTrace::center, behind);
    track->frame_at_single_precision(TrackTrace::center, coord_behind, true, frames[1]);
    auto const placement_position = Vector3{.x = static_cast<float>(placement->position.x), .y = static_cast<float>(placement->position.y),
                                            .z = static_cast<float>(placement->position.z)};
    for (auto& frame : frames) {
        place_frame(frame, placement_position, placement->inverted);
    }
    auto const half_width = static_cast<float>(half_width_double);
    auto const half_extent = tube_width * 0.5f;
    std::array<Vector3, 8> points;
    points[0] = {.x = -half_width, .y = 0.0f, .z = -half_width};
    points[1] = {.x = -half_width, .y = 0.0f, .z = half_width};
    points[2] = {.x = half_width, .y = 0.0f, .z = -half_width};
    points[3] = {.x = half_width, .y = 0.0f, .z = half_width};
    points[4] = {.x = -half_extent, .y = tube_height, .z = 0.0f};
    points[5] = {.x = -half_extent, .y = tube_height, .z = 0.0f};
    points[6] = {.x = half_extent, .y = tube_height, .z = 0.0f};
    points[7] = {.x = half_extent, .y = tube_height, .z = 0.0f};
    points[4] = transformed_point(frames[0], points[4]);
    points[5] = transformed_point(frames[1], points[5]);
    points[6] = transformed_point(frames[0], points[6]);
    points[7] = transformed_point(frames[1], points[7]);
    float best_distance = 0;
    float best_angle = 0;
    for (std::int32_t step = 0; step != 100; ++step) {
        auto const angle = static_cast<float>(static_cast<double>(step) * 0x1.015bf9217271ap-4);
        auto rotated = *matrix;
        rotated.rotate_locally_around_y(angle);
        auto const first = transformed_point(rotated, points[0]);
        auto const second = transformed_point(rotated, points[1]);
        auto const third = transformed_point(rotated, points[2]);
        auto const fourth = transformed_point(rotated, points[3]);
        auto const total = engine::squared_distance(first, points[4]) + engine::squared_distance(second, points[5]) + engine::squared_distance(third, points[6]) +
                           engine::squared_distance(fourth, points[7]);
        if (total < best_distance || step == 0) {
            best_distance = total;
            best_angle = angle;
        }
    }
    auto rotated = *matrix;
    rotated.rotate_locally_around_y(best_angle);
    auto folded = static_cast<double>(best_angle) / QUARTER_TURN;
    folded = folded - std::floor(folded);
    folded = folded * QUARTER_TURN;
    auto const mirrored = QUARTER_TURN - folded;
    auto const cosine = static_cast<float>(std::cos(folded > EIGHTH_TURN ? mirrored : folded));
    for (auto& row : rotated.rows) {
        row[0] = row[0] * cosine;
        row[1] = row[1] * cosine;
        row[2] = row[2] * cosine;
    }
    for (std::size_t index = 0; index != 4; ++index) {
        points[index] = transformed_point(rotated, points[index]);
    }
    builder->set_default_material(support_material.get());
    builder->add_flat_quad(points[4], points[0], points[1], points[5], nullptr);
    builder->add_flat_quad(points[5], points[1], points[3], points[7], nullptr);
    builder->add_flat_quad(points[6], points[7], points[3], points[2], nullptr);
    builder->add_flat_quad(points[4], points[6], points[2], points[0], nullptr);
    builder->add_flat_quad(points[4], points[5], points[7], points[6], nullptr);
    builder->set_default_material(nullptr);
    TextureMappingOptions const mapping;
    apply_box_texture_mapping(static_cast<engine::MeshBase*>(builder->mesh.get()), mapping);
    if (path.text.empty()) {
        return;
    }
    std::int32_t const options = type;
    auto const model = scene_object_cache_instance->load_cached_model(context, &path, &options, &mapping.scale);
    if (model.get() == nullptr) {
        return;
    }
    auto scaled = *matrix;
    auto const previous_normalizes = builder->normalizes_vectors;
    builder->normalizes_vectors = true;
    auto const doubled = half_width_double + half_width_double;
    auto const widened = doubled > beam_double ? static_cast<float>(doubled) : beam_size;
    auto const scale = widened + 0.12f;
    Vector3 const bolt_scale = {.x = scale, .y = 1.0f, .z = scale};
    for (auto& row : scaled.rows) {
        row[0] = scale * row[0];
        row[2] = scale * row[2];
    }
    builder->push_matrix();
    builder->multiply(scaled);
    model.get()->append_model_to_builder(builder,
                                         {.scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f},
                                          .offset_position = {.x = matrix->rows[0][3], .y = matrix->rows[1][3], .z = matrix->rows[2][3]},
                                          .randomizes_offset = true},
                                         nullptr);
    builder->pop_matrix();
    if (near_detail && model->collision != nullptr) {
        builder->push_matrix();
        builder->multiply(*matrix);
        auto const frame = builder->current_matrix();
        BoltPlacementOptions const bolt_options;
        target->place_bolt_instances(&model->collision->nodes, context, table, &BOLT_RENDER_LAYERS, &frame, &bolt_options, &bolt_scale,
                                     sky_light_factor, scale);
        builder->pop_matrix();
    }
    builder->normalizes_vectors = previous_normalizes;
}

namespace {
constexpr std::uint64_t placement_bit(RailConnectorPlacementType type) {
    return std::uint64_t{1} << static_cast<std::uint32_t>(type);
}

constexpr std::uint64_t doubled_placement_mask =
    placement_bit(RailConnectorPlacementType::four_d_horizontal_b) | placement_bit(RailConnectorPlacementType::four_d_vertical_b) |
    placement_bit(RailConnectorPlacementType::four_d_aligned_b) | placement_bit(RailConnectorPlacementType::four_d_special_aligned_b) |
    placement_bit(RailConnectorPlacementType::four_d_special_horizontal_b);

constexpr std::uint64_t fixed_placement_mask = placement_bit(RailConnectorPlacementType::four_d_aligned_a) |
                                               placement_bit(RailConnectorPlacementType::four_d_aligned_b) |
                                               placement_bit(RailConnectorPlacementType::four_d_special_aligned_b);

constexpr std::uint32_t PLACEMENT_TYPE_LIMIT = 0x2a;

constexpr std::array<float, 4> TURN_DEGREES = {0.0f, 90.0f, 180.0f, 270.0f};

float distance_between(Vector3 const& from, Vector3 const& to) {
    auto const x = from.x - to.x;
    auto const y = from.y - to.y;
    auto const z = from.z - to.z;
    return std::sqrt(z * z + (x * x + y * y));
}

struct PairLane {
    float first;
    float second;
};

PairLane lane_distance(Vector3 const& first_from, Vector3 const& first_to, Vector3 const& second_from, Vector3 const& second_to) {
    return {.first = distance_between(first_from, first_to), .second = distance_between(second_from, second_to)};
}

PairLane lane_sum(PairLane const& left, PairLane const& right) {
    return {.first = left.first + right.first, .second = left.second + right.second};
}
}

void FinalRenderCreateRascInput::build_rail_connector_tube_pair(engine::JobState* context, engine::Matrix4x3rm<float> const* matrix, engine::FilePath* model_path,
                                                                  float tube_width, float tube_height) {
    auto const placement_type = static_cast<std::uint32_t>(placement->placement_type);
    auto const below_limit = placement_type < PLACEMENT_TYPE_LIMIT;
    auto const shifted_doubled = static_cast<std::uint32_t>(doubled_placement_mask >> (placement_type & 63));
    auto const shifted_fixed = static_cast<std::uint32_t>(fixed_placement_mask >> (placement_type & 63));
    auto const doubled = below_limit && (shifted_doubled & 1) != 0;
    auto const fixed_angle = below_limit && (shifted_fixed & 1) != 0;
    auto* const track = track_host;
    auto const position_x = static_cast<float>(placement->position.x);
    auto const position_y = static_cast<float>(placement->position.y);
    auto const position_z = static_cast<float>(placement->position.z);
    auto const half_first = tube_width * 0.5f;
    auto const inner_half = half_first + (-0.03f);
    auto const reach = half_first * 0.8f;
    auto const distance = track->trace_distance(TrackTrace::center, StepCoord{placement->step_coord});
    auto const length_ahead = track->trace_length(TrackTrace::center);
    auto const closed_ahead = track->is_closed_circuit();
    auto const ahead = advance_track_position(closed_ahead, false, length_ahead, distance, static_cast<double>(reach));
    auto const coord_ahead = track->step_coord_from_distance(TrackTrace::center, ahead);
    std::array<Matrix, 2> frames;
    track->frame_at_single_precision(TrackTrace::center, coord_ahead, true, frames[0]);
    auto const length_behind = track->trace_length(TrackTrace::center);
    auto const negated_reach = -(half_first * 0.8f);
    auto const closed_behind = track->is_closed_circuit();
    auto const behind = advance_track_position(closed_behind, false, length_behind, distance, static_cast<double>(negated_reach));
    auto const coord_behind = track->step_coord_from_distance(TrackTrace::center, behind);
    track->frame_at_single_precision(TrackTrace::center, coord_behind, true, frames[1]);
    frames[0].translate_locally(position_x, position_y, position_z);
    frames[1].translate_locally(position_x, position_y, position_z);
    auto const inner_second = tube_height + (-0.03f);
    auto const inner_reach = reach + (-0.0127f);
    auto const negated_half = -(tube_width * 0.5f);
    std::array<Vector3, 16> outer;
    std::array<Vector3, 16> inner;
    outer[0] = {.x = half_first, .y = tube_height, .z = 0.0f};
    outer[1] = {.x = negated_half, .y = tube_height, .z = 0.0f};
    outer[2] = {.x = negated_half, .y = tube_height, .z = 0.0f};
    outer[3] = {.x = half_first, .y = tube_height, .z = 0.0f};
    inner[0] = {.x = inner_half, .y = inner_second, .z = 0.0f};
    inner[1] = {.x = -inner_half, .y = inner_second, .z = 0.0f};
    inner[2] = {.x = -inner_half, .y = inner_second, .z = 0.0f};
    inner[3] = {.x = inner_half, .y = inner_second, .z = 0.0f};
    outer[4] = {.x = half_first, .y = 0.0f, .z = negated_reach};
    outer[5] = {.x = negated_half, .y = 0.0f, .z = negated_reach};
    outer[6] = {.x = negated_half, .y = 0.0f, .z = reach};
    outer[7] = {.x = half_first, .y = 0.0f, .z = reach};
    inner[4] = {.x = inner_half, .y = 0.0f, .z = -inner_reach};
    inner[5] = {.x = -inner_half, .y = 0.0f, .z = -inner_reach};
    inner[6] = {.x = -inner_half, .y = 0.0f, .z = inner_reach};
    inner[7] = {.x = inner_half, .y = 0.0f, .z = inner_reach};
    if (doubled) {
        auto const shift = 0.4572f;
        auto const back = -0.4572f;
        auto const zero = 0.0f;
        auto const raised_second = tube_height + zero;
        auto const raised_inner = inner_second + zero;
        auto const outer_low = half_first + back;
        auto const outer_high = half_first + shift;
        auto const inner_high = inner_half + shift;
        auto const inner_low = inner_half + back;
        auto const outer_left = shift - half_first;
        auto const outer_right = back - half_first;
        auto const inner_left = shift - inner_half;
        auto const inner_right = back - inner_half;
        auto const original_outer = outer;
        auto const original_inner = inner;
        outer[0] = {.x = outer_low, .y = tube_height, .z = 0.0f};
        outer[1] = {.x = outer_right, .y = tube_height, .z = 0.0f};
        outer[2] = {.x = outer_right, .y = tube_height, .z = 0.0f};
        outer[3] = {.x = outer_low, .y = tube_height, .z = 0.0f};
        inner[0] = {.x = inner_low, .y = inner_second, .z = 0.0f};
        inner[1] = {.x = inner_right, .y = inner_second, .z = 0.0f};
        inner[2] = {.x = inner_right, .y = inner_second, .z = 0.0f};
        inner[3] = {.x = inner_low, .y = inner_second, .z = 0.0f};
        outer[8] = {.x = outer_high, .y = raised_second, .z = 0.0f};
        outer[9] = {.x = outer_left, .y = raised_second, .z = 0.0f};
        outer[10] = {.x = outer_left, .y = raised_second, .z = 0.0f};
        outer[11] = {.x = outer_high, .y = raised_second, .z = 0.0f};
        inner[8] = {.x = inner_high, .y = raised_inner, .z = 0.0f};
        inner[9] = {.x = inner_left, .y = raised_inner, .z = 0.0f};
        inner[10] = {.x = inner_left, .y = raised_inner, .z = 0.0f};
        inner[11] = {.x = inner_high, .y = raised_inner, .z = 0.0f};
        outer[12] = {.x = outer_high, .y = 0.0f, .z = zero - reach};
        outer[4] = {.x = outer_low, .y = 0.0f, .z = negated_reach};
        outer[5] = {.x = original_outer[5].x + back, .y = 0.0f, .z = negated_reach};
        outer[6] = {.x = original_outer[6].x + back, .y = 0.0f, .z = reach};
        outer[7] = {.x = original_outer[7].x + back, .y = 0.0f, .z = reach};
        outer[13] = {.x = original_outer[5].x + shift, .y = original_outer[5].y + zero, .z = original_outer[5].z + zero};
        outer[14] = {.x = original_outer[6].x + shift, .y = original_outer[6].y + zero, .z = original_outer[6].z + zero};
        outer[15] = {.x = original_outer[7].x + shift, .y = original_outer[7].y + zero, .z = original_outer[7].z + zero};
        inner[4] = {.x = original_inner[4].x + back, .y = 0.0f, .z = original_inner[4].z};
        inner[5] = {.x = original_inner[5].x + back, .y = 0.0f, .z = original_inner[5].z};
        inner[6] = {.x = original_inner[6].x + back, .y = 0.0f, .z = original_inner[6].z};
        inner[7] = {.x = original_inner[7].x + back, .y = 0.0f, .z = original_inner[7].z};
        inner[12] = {.x = original_inner[4].x + shift, .y = original_inner[4].y + zero, .z = original_inner[4].z + zero};
        inner[13] = {.x = original_inner[5].x + shift, .y = original_inner[5].y + zero, .z = original_inner[5].z + zero};
        inner[14] = {.x = original_inner[6].x + shift, .y = original_inner[6].y + zero, .z = original_inner[6].z + zero};
        inner[15] = {.x = original_inner[7].x + shift, .y = original_inner[7].y + zero, .z = original_inner[7].z + zero};
    }
    outer[0] = transformed_point(frames[0], outer[0]);
    inner[0] = transformed_point(frames[0], inner[0]);
    outer[2] = transformed_point(frames[1], outer[2]);
    inner[2] = transformed_point(frames[1], inner[2]);
    if (doubled) {
        outer[8] = transformed_point(frames[0], outer[8]);
        inner[8] = transformed_point(frames[0], inner[8]);
        outer[10] = transformed_point(frames[1], outer[10]);
        inner[10] = transformed_point(frames[1], inner[10]);
    }
    outer[1] = transformed_point(frames[0], outer[1]);
    inner[1] = transformed_point(frames[0], inner[1]);
    outer[3] = transformed_point(frames[1], outer[3]);
    inner[3] = transformed_point(frames[1], inner[3]);
    if (doubled) {
        outer[9] = transformed_point(frames[0], outer[9]);
        inner[9] = transformed_point(frames[0], inner[9]);
        outer[11] = transformed_point(frames[1], outer[11]);
        inner[11] = transformed_point(frames[1], inner[11]);
    }
    Matrix chosen;
    if (fixed_angle) {
        chosen = *matrix;
    } else {
        float best_total = 0;
        for (std::size_t index = 0; index != TURN_DEGREES.size(); ++index) {
            auto const angle = engine::radians(TURN_DEGREES[index]);
            auto rotated = *matrix;
            rotated.rotate_locally_around_y(angle);
            auto const rotated_4 = transformed_point(rotated, outer[4]);
            auto const rotated_5 = transformed_point(rotated, outer[5]);
            auto const rotated_6 = transformed_point(rotated, outer[6]);
            auto const rotated_7 = transformed_point(rotated, outer[7]);
            auto const first_pair = distance_between(outer[0], outer[1]) + distance_between(outer[1], rotated_5);
            auto const first_chain = distance_between(rotated_5, rotated_4) + first_pair;
            auto const first_total = (distance_between(rotated_4, outer[0]) + first_chain) + 0.0f;
            auto const second_pair = distance_between(outer[3], outer[2]) + distance_between(outer[2], rotated_6);
            auto const second_chain = distance_between(rotated_6, rotated_7) + second_pair;
            auto const tail = first_total + (distance_between(rotated_7, outer[3]) + second_chain);
            auto const around = lane_distance(outer[1], rotated_5, outer[0], rotated_4);
            auto const across = lane_sum(lane_distance(rotated_5, rotated_6, rotated_4, rotated_7), around);
            auto const closing = lane_distance(rotated_6, outer[2], rotated_7, outer[3]);
            auto const gathered = lane_sum(across, closing);
            auto const sides = lane_distance(outer[2], outer[1], outer[3], outer[0]);
            auto const lanes = lane_sum(sides, gathered);
            auto const total = lanes.first + (lanes.second + tail);
            if (index == 0 || total < best_total) {
                chosen = rotated;
                best_total = total;
            }
        }
    }
    outer[4] = transformed_point(chosen, outer[4]);
    inner[4] = transformed_point(chosen, inner[4]);
    if (doubled) {
        outer[12] = transformed_point(chosen, outer[12]);
        inner[12] = transformed_point(chosen, inner[12]);
    }
    outer[5] = transformed_point(chosen, outer[5]);
    inner[5] = transformed_point(chosen, inner[5]);
    if (doubled) {
        outer[13] = transformed_point(chosen, outer[13]);
        inner[13] = transformed_point(chosen, inner[13]);
    }
    outer[6] = transformed_point(chosen, outer[6]);
    inner[6] = transformed_point(chosen, inner[6]);
    if (doubled) {
        outer[14] = transformed_point(chosen, outer[14]);
        inner[14] = transformed_point(chosen, inner[14]);
    }
    outer[7] = transformed_point(chosen, outer[7]);
    inner[7] = transformed_point(chosen, inner[7]);
    if (doubled) {
        outer[15] = transformed_point(chosen, outer[15]);
        inner[15] = transformed_point(chosen, inner[15]);
    }
    auto material = engine::Material::create();
    material->set_name_text("AUTOMAIN");
    auto const thickness = 0.0254f;
    auto* const material_object = material.get();
    builder->add_slab(material_object, outer[0], outer[1], outer[5], outer[4], thickness);
    builder->add_slab(material_object, outer[3], outer[2], outer[6], outer[7], thickness);
    builder->add_slab(material_object, inner[0], inner[4], inner[7], inner[3], thickness);
    builder->add_slab(material_object, inner[1], inner[5], inner[6], inner[2], thickness);
    if (doubled) {
        builder->add_slab(material_object, outer[8], outer[9], outer[13], outer[12], thickness);
        builder->add_slab(material_object, outer[11], outer[10], outer[14], outer[15], thickness);
        builder->add_slab(material_object, inner[8], inner[12], inner[15], inner[11], thickness);
        builder->add_slab(material_object, inner[9], inner[13], inner[14], inner[10], thickness);
    }
    apply_box_texture_mapping(static_cast<engine::MeshBase*>(builder->mesh.get()), {});
    build_rail_connector_model(context, builder, target, table, model_path, matrix, sky_light_factor, near_detail,
                               unpainted_metal);
}
}
