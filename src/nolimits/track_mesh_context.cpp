#include "nolimits/track_mesh_context.hpp"

#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/matrix.hpp"
#include "engine/model.hpp"
#include "engine/scalar_math.hpp"
#include "engine/string_tools.hpp"
#include "engine/vector.hpp"
#include "nolimits/arrow_flange_parameters.hpp"
#include "nolimits/auto_remove_temp_trigger.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/branch_track.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/final_render.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/gerstlauer_track_mesh_options.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/tie_frame_beam.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_listener.hpp"
#include "nolimits/zierer_tie_beams.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::int32_t FLANGE_BOLT_COUNT = 16;

constexpr float FLANGE_Y = -1.2954f;

constexpr float FLANGE_RADIUS = 0.34f;

constexpr float FLANGE_INNER_RADIUS = 0.254f;
}

void TrackMeshContext::place_arrow_4d_flange(bool nuts, float x) {
    auto const parameters = arrow_flange_parameters();
    auto* const material = output->main_material();
    if (nuts) {
        place_nut_flange(FLANGE_BOLT_COUNT, material, &parameters, x, FLANGE_Y, 0.0f, FLANGE_RADIUS, FLANGE_INNER_RADIUS);
        return;
    }
    place_bolt_flange(FLANGE_BOLT_COUNT, material, &parameters, x, FLANGE_Y, 0.0f, FLANGE_RADIUS, FLANGE_INNER_RADIUS);
}

void TrackMeshContext::spawn_track_scene_object(TrackTriggerListener* description) {
    if (level != TrackMeshLevel::highest) {
        return;
    }
    auto* const base_track = track->base_track;
    if (base_track == nullptr) {
        return;
    }
    engine::IntrusivePointer<AutoRemoveTempTrigger> const object(new AutoRemoveTempTrigger());
    object->branch_track = engine::IntrusivePointer<BranchTrack>::retained(static_cast<BranchTrack*>(base_track));
    auto const coord = track->step_coord_from_distance(TrackTrace::center, step_begin);
    auto const position = track->vertex_span_position_from_step_coord(coord);
    object->trigger = object->branch_track->create_trigger(position);
    object->trigger->add_listener(description);
    track->host_object(object.get());
}

void TrackMeshContext::place_band_m_tie_bolts(std::int32_t nuts, TieBoltVariant variant) {
    auto const place_bolt = [&](float x, float y, float z, float spread) {
        if (nuts != 0) {
            place_rotated_half_turn(1, x, y, z, spread);
            return;
        }
        place(0, x, y, z, spread);
    };
    auto const base_offset = variant == TieBoltVariant::lowered ? -0.39f : 0.0f;
    float denominator = 0;
    float span_start = 0;
    bool stops_after_first_rows = false;
    bool stops_after_second_rows = false;
    if (variant == TieBoltVariant::larger) {
        denominator = 7.0f;
        span_start = -1.006f;
        stops_after_second_rows = true;
    } else {
        denominator = variant != TieBoltVariant::largest ? 5.0f : 9.0f;
        span_start = variant != TieBoltVariant::largest ? -0.735f : -1.406f;
        stops_after_first_rows = variant != TieBoltVariant::largest;
    }
    auto const lower_shift = -0.15f;
    auto const lower_edge = base_offset + lower_shift;
    auto const upper_edge = base_offset + span_start;
    auto const span = span_start + 0.15f;
    auto const first_row = base_offset + (span / denominator + lower_shift);
    auto const second_row = base_offset + ((span + span) / denominator + lower_shift);
    auto const third_row = base_offset + (span * 3.0f / denominator + lower_shift);
    auto const near_y = 0.01f;
    auto const far_y = -0.05f;
    auto const bolt_z = 0.03f;
    auto const bolt_spread = 0.02f;
    auto const outer_negative = -0.294f;
    auto const outer_positive = 0.294f;
    place_bolt(0.5f, near_y, bolt_z, bolt_spread);
    place_bolt(0.5f, far_y, bolt_z, bolt_spread);
    place_bolt(-0.5f, near_y, bolt_z, bolt_spread);
    place_bolt(-0.5f, far_y, bolt_z, bolt_spread);
    auto const inner_negative = -0.1764f;
    auto const middle_negative = -0.058799997f;
    auto const middle_positive = 0.058799982f;
    auto const inner_positive = 0.1764f;
    for (auto const x : {outer_negative, inner_negative, middle_negative, middle_positive, inner_positive, outer_positive}) {
        place_bolt(x, lower_edge, bolt_z, bolt_spread);
        place_bolt(x, upper_edge, bolt_z, bolt_spread);
    }
    place_bolt(outer_negative, first_row, bolt_z, bolt_spread);
    place_bolt(outer_positive, first_row, bolt_z, bolt_spread);
    place_bolt(outer_negative, second_row, bolt_z, bolt_spread);
    place_bolt(outer_positive, second_row, bolt_z, bolt_spread);
    place_bolt(outer_negative, third_row, bolt_z, bolt_spread);
    place_bolt(outer_positive, third_row, bolt_z, bolt_spread);
    auto const fourth_row = base_offset + (span * 4.0f / denominator + lower_shift);
    place_bolt(outer_negative, fourth_row, bolt_z, bolt_spread);
    place_bolt(outer_positive, fourth_row, bolt_z, bolt_spread);
    if (stops_after_first_rows) {
        return;
    }
    auto const fifth_row = base_offset + (span * 5.0f / denominator + lower_shift);
    place_bolt(outer_negative, fifth_row, bolt_z, bolt_spread);
    place_bolt(outer_positive, fifth_row, bolt_z, bolt_spread);
    auto const sixth_row = base_offset + (span * 6.0f / denominator + lower_shift);
    place_bolt(outer_negative, sixth_row, bolt_z, bolt_spread);
    place_bolt(outer_positive, sixth_row, bolt_z, bolt_spread);
    if (stops_after_second_rows) {
        return;
    }
    auto const seventh_row = base_offset + (span * 7.0f / denominator + lower_shift);
    place_bolt(outer_negative, seventh_row, bolt_z, bolt_spread);
    place_bolt(outer_positive, seventh_row, bolt_z, bolt_spread);
    auto const eighth_row = base_offset + (span * 8.0f / denominator + lower_shift);
    place_bolt(outer_negative, eighth_row, bolt_z, bolt_spread);
    place_bolt(outer_positive, eighth_row, bolt_z, bolt_spread);
}

void TrackMeshContext::place_dive_tie_bolts(std::int32_t nuts, TieBoltVariant variant) {
    auto const place_bolt = [&](float x, float y, float z, float spread) {
        if (nuts != 0) {
            place_rotated_half_turn(1, x, y, z, spread);
            return;
        }
        place(0, x, y, z, spread);
    };
    auto const base_offset = variant == TieBoltVariant::lowered ? -0.125f : 0.0f;
    float denominator = 0;
    float span_start = 0;
    bool stops_after_first_rows = false;
    bool stops_after_second_rows = false;
    if (variant == TieBoltVariant::larger) {
        denominator = 6.0f;
        span_start = -1.194f;
        stops_after_second_rows = true;
    } else {
        denominator = variant != TieBoltVariant::largest ? 5.0f : 7.0f;
        span_start = variant != TieBoltVariant::largest ? -1.025f : -1.363f;
        stops_after_first_rows = variant != TieBoltVariant::largest;
    }
    auto const lower_shift = -0.179f;
    auto const lower_edge = base_offset + lower_shift;
    auto const upper_edge = base_offset + span_start;
    auto const span = span_start + 0.179f;
    auto const first_row = base_offset + (span / denominator + lower_shift);
    auto const bolt_z = 0.026f;
    auto const bolt_spread = 0.031f;
    auto const wide_x = 0.773f;
    auto const near_y = 0.027f;
    auto const far_y = -0.057f;
    place_bolt(wide_x, near_y, bolt_z, bolt_spread);
    place_bolt(wide_x, far_y, bolt_z, bolt_spread);
    place_bolt(-wide_x, near_y, bolt_z, bolt_spread);
    place_bolt(-wide_x, far_y, bolt_z, bolt_spread);
    auto const outer_negative = -0.536f;
    auto const outer_positive = 0.536f;
    for (auto const x : {outer_negative, -0.38285714f, -0.2297143f, -0.076571435f,
                         0.076571405f, 0.22971427f, 0.38285714f, outer_positive}) {
        place_bolt(x, lower_edge, bolt_z, bolt_spread);
        place_bolt(x, upper_edge, bolt_z, bolt_spread);
    }
    place_bolt(outer_negative, first_row, bolt_z, bolt_spread);
    place_bolt(outer_positive, first_row, bolt_z, bolt_spread);
    auto const second_row = base_offset + ((span + span) / denominator + lower_shift);
    place_bolt(outer_negative, second_row, bolt_z, bolt_spread);
    place_bolt(outer_positive, second_row, bolt_z, bolt_spread);
    auto const third_row = base_offset + (span * 3.0f / denominator + lower_shift);
    place_bolt(outer_negative, third_row, bolt_z, bolt_spread);
    place_bolt(outer_positive, third_row, bolt_z, bolt_spread);
    auto const fourth_row = base_offset + (span * 4.0f / denominator + lower_shift);
    place_bolt(outer_negative, fourth_row, bolt_z, bolt_spread);
    place_bolt(outer_positive, fourth_row, bolt_z, bolt_spread);
    if (stops_after_first_rows) {
        return;
    }
    auto const fifth_row = base_offset + (span * 5.0f / denominator + lower_shift);
    place_bolt(outer_negative, fifth_row, bolt_z, bolt_spread);
    place_bolt(outer_positive, fifth_row, bolt_z, bolt_spread);
    if (stops_after_second_rows) {
        return;
    }
    auto const sixth_row = base_offset + (span * 6.0f / denominator + lower_shift);
    place_bolt(outer_negative, sixth_row, bolt_z, bolt_spread);
    place_bolt(outer_positive, sixth_row, bolt_z, bolt_spread);
}

namespace {
struct FlangeSegments {
    bool placed;
    std::int32_t segments;
    std::int32_t count;
};

FlangeSegments flange_segments(TrackMeshLevel level, std::int32_t count, float radius) {
    auto const scaled = (radius + -0.1f) / 0.1f;
    auto const clamped = std::fmin(scaled, 1.0f);
    auto const limited = scaled > 0.0f ? clamped : scaled;
    auto const desired = static_cast<std::int32_t>(limited * 12.0f + 12.0f);
    auto const segments = desired > count ? desired : count;
    if (level == TrackMeshLevel::highest) {
        return {.placed = segments >= 3, .segments = segments, .count = count};
    }
    if (level != TrackMeshLevel::high) {
        return {.placed = false, .segments = segments, .count = count};
    }
    auto const half = static_cast<float>(segments) * 0.5f;
    auto const rounding = half < 0.0f ? -0.49999988f : 0.5f;
    auto const halved = static_cast<std::int32_t>(half + rounding);
    return {.placed = true, .segments = halved > 3 ? halved : 3, .count = 0};
}
}

void TrackMeshContext::place_bolt_flange(std::int32_t count, engine::RefObject* material, BoltFlangeParameters const* parameters, float x, float y,
                                         float height, float radius, float inner_radius) {
    auto const placement = flange_segments(level, count, radius);
    if (!placement.placed) {
        return;
    }
    nolimits::place_bolt_flange(job_state, builder, &target, render_style, placement.segments, placement.count, material, parameters, x, y,
                                height, radius, inner_radius, sky_light_factor);
}

void TrackMeshContext::place_nut_flange(std::int32_t count, engine::RefObject* material, BoltFlangeParameters const* parameters, float x, float y,
                                        float height, float radius, float inner_radius) {
    auto const placement = flange_segments(level, count, radius);
    if (!placement.placed) {
        return;
    }
    nolimits::place_nut_flange(job_state, builder, &target, render_style, placement.segments, placement.count, material, parameters, x, y,
                               height, radius, inner_radius, sky_light_factor);
}

namespace {
constexpr std::uint32_t BOLT_RENDER_LAYERS = 0x10000;
}

std::int32_t TrackMeshContext::select_bolt_or_nut_type(std::int32_t is_nut, bool is_second_variant) {
    auto const offset = is_second_variant ? 1 : 0;
    return is_nut != 0 ? 3 + offset : 1 + offset;
}

void TrackMeshContext::place(std::int32_t is_nut, float x, float y, float z, float spread) {
    if (level != TrackMeshLevel::highest) {
        return;
    }
    auto const matrix = builder->current_matrix();
    engine::Vector3<float> const position = {.x = x, .y = y, .z = z};
    auto const type = select_bolt_or_nut_type(is_nut, false);
    std::uint32_t const render_layers = BOLT_RENDER_LAYERS;
    target.place_bolt_or_nut(job_state, render_style, &matrix, &position, type, &render_layers, spread, sky_light_factor);
}

void TrackMeshContext::place_oriented(engine::Vector3<float> const* direction, std::int32_t is_nut, float x, float y, float z, float spread) {
    if (level != TrackMeshLevel::highest) {
        return;
    }
    auto const moves = x != 0.0f || y != 0.0f;
    auto const lifts = z != 0.0f;
    auto const direction_x = direction->x;
    auto const direction_z = direction->z;
    auto const yaws = direction_x != 0.0f || direction_z != -1.0f;
    auto yaw = 0.0f;
    if (yaws) {
        yaw = std::atan2(-direction_x, -direction_z);
    }
    auto const translates = moves || lifts;
    auto const direction_y = direction->y;
    auto pitch = 0.0f;
    auto pitches = false;
    if (direction_y != 0.0f) {
        auto const squared_x = direction_x * direction_x;
        auto const squared_z = direction_z * direction_z;
        pitch = std::atan2(direction_y, std::sqrt(squared_x + squared_z));
        pitches = true;
    }
    auto const transforms = pitches || translates || yaws;
    if (transforms) {
        builder->push_matrix();
        if (translates) {
            builder->translate(x, y, z);
        }
        if (yaws) {
            builder->rotate_around_y(yaw);
        }
        if (pitches) {
            builder->rotate_around_x(pitch);
        }
    }
    auto const matrix = builder->current_matrix();
    engine::Vector3<float> const position = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    auto const type = select_bolt_or_nut_type(is_nut, false);
    std::uint32_t const render_layers = BOLT_RENDER_LAYERS;
    target.place_bolt_or_nut(job_state, render_style, &matrix, &position, type, &render_layers, spread, sky_light_factor);
    if (transforms) {
        builder->pop_matrix();
    }
}

void TrackMeshContext::place_rotated_half_turn(std::int32_t is_nut, float x, float y, float z, float spread) {
    if (level != TrackMeshLevel::highest) {
        return;
    }
    builder->push_matrix();
    builder->rotate_around_y(engine::radians(180.0f));
    auto const matrix = builder->current_matrix();
    engine::Vector3<float> const position = {.x = x, .y = y, .z = z};
    auto const type = select_bolt_or_nut_type(is_nut, false);
    std::uint32_t const render_layers = BOLT_RENDER_LAYERS;
    target.place_bolt_or_nut(job_state, render_style, &matrix, &position, type, &render_layers, spread, sky_light_factor);
    builder->pop_matrix();
}

void TrackMeshContext::place_rotated_half_turn_ring(std::int32_t count, float x, float y, float z, float radius, float spread, float phase) {
    for (std::int32_t index = 0; index < count; ++index) {
        auto const angle = (static_cast<float>(index) + phase) / static_cast<float>(count) * engine::radians(360.0f);
        auto const sine = std::sin(angle);
        auto const cosine = std::cos(angle);
        place_rotated_half_turn(1, radius * sine + x, radius * cosine + y, z, spread);
    }
}

void TrackMeshContext::place_ring(std::int32_t count, float x, float y, float z, float radius, float spread, float phase) {
    for (std::int32_t index = 0; index < count; ++index) {
        auto const angle = (static_cast<float>(index) + phase) / static_cast<float>(count) * engine::radians(360.0f);
        auto const sine = std::sin(angle);
        auto const cosine = std::cos(angle);
        place(0, radius * sine + x, radius * cosine + y, z, spread);
    }
}

namespace {
using Frame = engine::Matrix4x3rm<float>;

constexpr float BEAM_SIZE = 0.055f;

constexpr float BEAM_LOWER = -0.02f;

constexpr float BEAM_UPPER = 0.02f;

constexpr float EDGE_OUTER = 0.45f;

constexpr float EDGE_SHORTENED = 0.33f;

constexpr float SIDE_OUTER = 0.43f;

constexpr float SIDE_SHORTENED = 0.34f;

constexpr float SIDE_INNER = 0.07f;

constexpr float SIDE_DEPTH = -0.1f;

constexpr float SIDE_INNER_DEPTH = -0.585f;

constexpr float BOLT_X = 0.488f;

constexpr float BOLT_UPPER_Y = 0.04f;

constexpr float BOLT_LOWER_Y = -0.055f;

constexpr float BOLT_DEPTH = 0.122f;

constexpr float BOLT_SPREAD = 0.023f;

constexpr float BOLT_EXTRA_X = 0.094f;

constexpr float BOLT_EXTRA_OUTER_Y = -0.636f;

bool frames_too_close(Frame const& first, Frame const& second) {
    auto const dx = first.rows[0][3] - second.rows[0][3];
    auto const dy = first.rows[1][3] - second.rows[1][3];
    auto const dz = first.rows[2][3] - second.rows[2][3];
    return std::sqrt(dz * dz + (dx * dx + dy * dy)) < 0.1f;
}
}

void TrackMeshContext::place_gerstlauer_1200_bolt(bool rotated_nut, float x, float y) {
    if (rotated_nut) {
        place_rotated_half_turn(1, x, y, BOLT_DEPTH, BOLT_SPREAD);
        return;
    }
    place(0, x, y, BOLT_DEPTH, BOLT_SPREAD);
}

void TrackMeshContext::place_gerstlauer_1200_corner_bolts(bool rotated_nut) {
    place_gerstlauer_1200_bolt(rotated_nut, BOLT_X, BOLT_UPPER_Y);
    place_gerstlauer_1200_bolt(rotated_nut, BOLT_X, BOLT_LOWER_Y);
    place_gerstlauer_1200_bolt(rotated_nut, -BOLT_X, BOLT_UPPER_Y);
    place_gerstlauer_1200_bolt(rotated_nut, -BOLT_X, BOLT_LOWER_Y);
}

void TrackMeshContext::place_gerstlauer_1200_extra_bolts(bool rotated_nut) {
    place_gerstlauer_1200_bolt(rotated_nut, BOLT_EXTRA_X, BOLT_EXTRA_OUTER_Y);
    place_gerstlauer_1200_bolt(rotated_nut, 0.0f, -0.563f);
    place_gerstlauer_1200_bolt(rotated_nut, -BOLT_EXTRA_X, BOLT_EXTRA_OUTER_Y);
}

void TrackMeshContext::add_gerstlauer_1200_frame_beams(BoxBeamOption const* box_options, bool three_tube, TrackStyleId style_id) const {
    if (step_index >= 1) {
        if (three_tube) {
            auto const first_variant = style_id != TrackStyleId::gerstlauer_1200_infinity || (step_index & 1) != 0;
            add_gerstlauer_1200_three_tube_frame_beams(box_options, first_variant, false, false, &start_frame, &frame);
        } else {
            add_gerstlauer_1200_frame_beam(box_options, false, false, &start_frame, &frame);
        }
    } else if (at_first_step && first_range_type == TrackAttachmentType::rail_connector_tie_gap) {
        if (three_tube) {
            add_gerstlauer_1200_three_tube_frame_beams(box_options, false, true, false, &first_range_frame, &frame);
        } else {
            add_gerstlauer_1200_frame_beam(box_options, true, false, &first_range_frame, &frame);
        }
    }
    if (at_last_step && second_range_type == TrackAttachmentType::rail_connector_tie_gap) {
        if (three_tube) {
            add_gerstlauer_1200_three_tube_frame_beams(box_options, false, false, true, &frame, &second_range_frame);
        } else {
            add_gerstlauer_1200_frame_beam(box_options, false, true, &frame, &second_range_frame);
        }
    }
}

void TrackMeshContext::add_gerstlauer_1200_frame_beam(BoxBeamOption const* beam_options, bool shortened_start, bool shortened_end,
                                                      Frame const* from_frame, Frame const* to_frame) const {
    if (frames_too_close(*from_frame, *to_frame)) {
        return;
    }
    auto inverse = frame;
    inverse.invert_rigid();
    auto const from_x = shortened_start ? -EDGE_SHORTENED : -EDGE_OUTER;
    auto const to_x = shortened_start ? EDGE_OUTER : (shortened_end ? EDGE_SHORTENED : EDGE_OUTER);
    add_tie_frame_beam(beam_options, inverse, *from_frame, {.x = from_x, .y = BEAM_LOWER, .z = BEAM_LOWER}, *to_frame,
                       {.x = to_x, .y = BEAM_LOWER, .z = BEAM_UPPER}, UPWARD_VECTOR, DOWNWARD_VECTOR, BEAM_SIZE, 0.0f);
}

void TrackMeshContext::add_gerstlauer_1200_three_tube_frame_beams(BoxBeamOption const* beam_options, bool first_variant, bool second_variant,
                                                                  bool third_variant, Frame const* from_frame, Frame const* to_frame) const {
    if (frames_too_close(*from_frame, *to_frame)) {
        return;
    }
    auto inverse = frame;
    inverse.invert_rigid();
    add_tie_frame_beam(beam_options, inverse, *from_frame, {.x = -EDGE_OUTER, .y = BEAM_LOWER, .z = BEAM_LOWER}, *to_frame,
                       {.x = EDGE_OUTER, .y = BEAM_LOWER, .z = BEAM_UPPER}, UPWARD_VECTOR, DOWNWARD_VECTOR, BEAM_SIZE, 0.0f);
    if (second_variant) {
        add_tie_frame_beam(beam_options, inverse, *from_frame, {.x = -SIDE_OUTER, .y = SIDE_DEPTH, .z = BEAM_LOWER}, *to_frame,
                           {.x = -SIDE_INNER, .y = SIDE_INNER_DEPTH, .z = BEAM_UPPER}, UPWARD_VECTOR, DOWNWARD_VECTOR, BEAM_SIZE, engine::radians(36.0f));
        add_tie_frame_beam(beam_options, inverse, *from_frame, {.x = SIDE_OUTER, .y = SIDE_DEPTH, .z = BEAM_LOWER}, *to_frame,
                           {.x = SIDE_INNER, .y = SIDE_INNER_DEPTH, .z = BEAM_UPPER}, UPWARD_VECTOR, DOWNWARD_VECTOR, BEAM_SIZE, -engine::radians(36.0f));
        return;
    }
    if (third_variant) {
        add_tie_frame_beam(beam_options, inverse, *to_frame, {.x = -SIDE_OUTER, .y = SIDE_DEPTH, .z = BEAM_LOWER}, *from_frame,
                           {.x = -SIDE_INNER, .y = SIDE_INNER_DEPTH, .z = BEAM_UPPER}, UPWARD_VECTOR, DOWNWARD_VECTOR, BEAM_SIZE, -engine::radians(36.0f));
        add_tie_frame_beam(beam_options, inverse, *to_frame, {.x = SIDE_OUTER, .y = SIDE_DEPTH, .z = BEAM_LOWER}, *from_frame,
                           {.x = SIDE_INNER, .y = SIDE_INNER_DEPTH, .z = BEAM_UPPER}, UPWARD_VECTOR, DOWNWARD_VECTOR, BEAM_SIZE, engine::radians(36.0f));
        return;
    }
    if (first_variant) {
        add_tie_frame_beam(beam_options, inverse, *to_frame, {.x = -SIDE_SHORTENED, .y = SIDE_DEPTH, .z = BEAM_UPPER}, *from_frame,
                           {.x = -SIDE_INNER, .y = SIDE_INNER_DEPTH, .z = BEAM_LOWER}, DOWNWARD_VECTOR, UPWARD_VECTOR, BEAM_SIZE, -engine::radians(36.0f));
        add_tie_frame_beam(beam_options, inverse, *to_frame, {.x = SIDE_SHORTENED, .y = SIDE_DEPTH, .z = BEAM_UPPER}, *from_frame,
                           {.x = SIDE_INNER, .y = SIDE_INNER_DEPTH, .z = BEAM_LOWER}, DOWNWARD_VECTOR, UPWARD_VECTOR, BEAM_SIZE, engine::radians(36.0f));
        return;
    }
    add_tie_frame_beam(beam_options, inverse, *from_frame, {.x = -SIDE_SHORTENED, .y = SIDE_DEPTH, .z = BEAM_LOWER}, *to_frame,
                       {.x = -SIDE_INNER, .y = SIDE_INNER_DEPTH, .z = BEAM_UPPER}, UPWARD_VECTOR, DOWNWARD_VECTOR, BEAM_SIZE, engine::radians(36.0f));
    add_tie_frame_beam(beam_options, inverse, *from_frame, {.x = SIDE_SHORTENED, .y = SIDE_DEPTH, .z = BEAM_LOWER}, *to_frame,
                       {.x = SIDE_INNER, .y = SIDE_INNER_DEPTH, .z = BEAM_UPPER}, UPWARD_VECTOR, DOWNWARD_VECTOR, BEAM_SIZE, -engine::radians(36.0f));
}

namespace {
constexpr std::uint32_t CARRY_PENDING_BIT = 2;

constexpr std::uint32_t CARRY_CHAIN_BIT = 4;
}

void TrackMeshContext::narrow_gerstlauer_extents(engine::Matrix4x3rm<float> const& first_matrix, engine::Matrix4x3rm<float> const& second_matrix,
                                                 bool begin_flag, bool end_flag) const {
    if (options == nullptr) {
        return;
    }
    auto* const gerstlauer_options = dynamic_cast<GerstlauerTrackMeshOptions*>(options);
    if (gerstlauer_options == nullptr) {
        return;
    }
    auto const dx = first_matrix.rows[0][3] - second_matrix.rows[0][3];
    auto const dy = first_matrix.rows[1][3] - second_matrix.rows[1][3];
    auto const dz = first_matrix.rows[2][3] - second_matrix.rows[2][3];
    double const distance = std::sqrt(dz * dz + (dx * dx + dy * dy));
    if (begin_flag) {
        gerstlauer_options->first_extent_set = true;
        gerstlauer_options->first_extent = gerstlauer_options->first_extent < distance ? gerstlauer_options->first_extent : distance;
    }
    if (end_flag) {
        gerstlauer_options->second_extent_set = true;
        gerstlauer_options->second_extent = gerstlauer_options->second_extent < distance ? gerstlauer_options->second_extent : distance;
    }
}

void TrackMeshContext::finish_carry(std::uint32_t previous, std::uint32_t pending, std::uint32_t chain) const {
    auto& word = carry->state;
    word = previous;
    if ((pending & 1) != 0) {
        previous |= CARRY_PENDING_BIT;
        word = previous;
        if ((chain & 1) != 0) {
            word = previous | CARRY_CHAIN_BIT;
        }
        return;
    }
    if (chain != 0) {
        word = previous | CARRY_CHAIN_BIT;
    }
}

void TrackMeshContext::place_schwarzkopf_beam(engine::Vector3<float> const& from, engine::Vector3<float> const& to, float thickness) const {
    auto* const material = output->tie_material();
    auto const beam_options = BoxBeamOption::noisy_texture;
    add_context_box_beam(material, &beam_options, &from, &to, thickness, thickness, 0.0f);
}

namespace {
constexpr std::uint32_t box_mapping_material_flag = 0x80000;
}

std::uint32_t TrackMeshContext::tube_options(engine::RefObject* material) {
    if (material == nullptr) {
        return 0;
    }
    auto const* const typed = static_cast<engine::Material const*>(material);
    if ((typed->flags & box_mapping_material_flag) != 0) {
        return 1;
    }
    return engine::starts_with(typed->name.c_str(), "AUTO") ? 1 : 0;
}

std::int32_t TrackMeshContext::tube_segments(TrackMeshLevel level) {
    if (level == TrackMeshLevel::highest) {
        return 12;
    }
    return level == TrackMeshLevel::high ? 10 : 8;
}

void TrackMeshContext::add_context_box_beam_with_up_vectors(engine::RefObject* material, BoxBeamOption const* beam_options, engine::Vector3<float> const* from,
                                                            engine::Vector3<float> const* to, bool has_start_up, engine::Vector3<float> const* start_up,
                                                            bool has_end_up, engine::Vector3<float> const* end_up, float width, float height, float roll) const {
    auto const copied_options = *beam_options;
    builder->add_box_beam(material, copied_options, *from, *to, width, height, roll, has_start_up, *start_up, has_end_up, *end_up);
}

void TrackMeshContext::add_context_profile_beam(engine::RefObject* material, ProfileBeamOption const* beam_options, engine::Vector3<float> const* from,
                                                engine::Vector3<float> const* to, float width, float height, float thickness, float roll) const {
    auto const copied_options = *beam_options;
    engine::Vector3<float> const no_end_up = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    engine::Vector3<float> const no_start_up = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    builder->add_profile_beam(material, copied_options, *from, *to, false, no_start_up, false, no_end_up, width, height, thickness, roll);
}

void TrackMeshContext::add_context_tube(engine::RefObject* material, engine::Vector3<float> const* from, engine::Vector3<float> const* to, bool has_start_up,
                                        engine::Vector3<float> const* start_up, bool has_end_up, engine::Vector3<float> const* end_up, float radius) const {
    std::uint32_t const tube_option_bits = tube_options(material);
    builder->add_tube(material, tube_segments(level), tube_option_bits, *from, *to, radius, has_start_up, *start_up, has_end_up, *end_up);
}

void TrackMeshContext::add_context_tube_without_up_vectors(engine::RefObject* material, engine::Vector3<float> const* from, engine::Vector3<float> const* to,
                                                           float radius) const {
    std::uint32_t const tube_option_bits = tube_options(material);
    engine::Vector3<float> const no_up = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    builder->add_tube(material, tube_segments(level), tube_option_bits, *from, *to, radius, false, no_up, false, no_up);
}

void TrackMeshContext::add_context_box_beam(engine::RefObject* material, BoxBeamOption const* beam_options, engine::Vector3<float> const* from,
                                            engine::Vector3<float> const* to, float width, float height, float roll) const {
    auto const copied_options = *beam_options;
    engine::Vector3<float> const start_up = {};
    engine::Vector3<float> const end_up = {};
    builder->add_box_beam(material, copied_options, *from, *to, width, height, roll, false, start_up, false, end_up);
}

namespace {
using Point = engine::Vector3<float>;

constexpr float MOTO_GP_BEAM_SIZE = 0.045f;
}

void TrackMeshContext::place_moto_gp_beam(engine::Matrix4x3rm<float> const& inverse, engine::Matrix4x3rm<float> const& first_frame, Point const& first_point,
                                          engine::Matrix4x3rm<float> const& second_frame, Point const& second_point, bool with_up_vectors) const {
    auto const from = transformed_point(inverse, transformed_point(first_frame, first_point));
    auto const to = transformed_point(inverse, transformed_point(second_frame, second_point));
    auto* const material = output->tie_material();
    auto const beam_options = BoxBeamOption::noisy_texture;
    if (!with_up_vectors) {
        add_context_box_beam(material, &beam_options, &from, &to, MOTO_GP_BEAM_SIZE, MOTO_GP_BEAM_SIZE, 0.0f);
        return;
    }
    Point const start_up = {.x = 0.0f, .y = 0.0f, .z = 1.0f};
    Point const end_up = {.x = 0.0f, .y = 0.0f, .z = -1.0f};
    add_context_box_beam_with_up_vectors(material, &beam_options, &from, &to, true, &start_up, true, &end_up, MOTO_GP_BEAM_SIZE, MOTO_GP_BEAM_SIZE, 0.0f);
}

namespace {
constexpr float TUBE_RADIUS = 0.035f;

constexpr float THIN_BEAM_SIZE = 0.06f;

constexpr float NARROW_RANGE_BEAM_SIZE = 0.07f;

constexpr float WIDE_END_BEAM_WIDTH = 0.1f;

constexpr float WIDE_END_BEAM_HEIGHT = 0.08f;

constexpr float WIDE_MIDDLE_BEAM_SIZE = 0.1f;

constexpr float WIDE_SIDE_BEAM_SIZE = 0.09f;

constexpr std::uint32_t SIGN_AND_LOW_BITS = 0x80000003u;

constexpr float INNER_Y = -0.09f;
}

void TrackMeshContext::add_zierer_escape_narrow_odd_step() const {
    auto const inverse = inverted_frame();
    auto const beam_options = zierer_tie_options(level);
    add_zierer_framed_box(beam_options, inverse, start_frame, frame_point(0.32f, -0.0f, -0.03f), end_frame,
                          frame_point(-0.32f, -0.0f, 0.03f), NARROW_RANGE_BEAM_SIZE);
}

void TrackMeshContext::add_zierer_escape_narrow_range_steps() const {
    auto const beam_options = zierer_tie_options(level);
    if (at_first_step && first_range_type == TrackAttachmentType::rail_connector_tie_gap) {
        auto const inverse = inverted_frame();
        add_zierer_framed_box(beam_options, inverse, first_range_frame, frame_point(0.28f, -0.0f, -0.03f),
                              frame, frame_point(-0.32f, -0.0f, 0.03f), NARROW_RANGE_BEAM_SIZE);
    }
    if (at_last_step && second_range_type == TrackAttachmentType::rail_connector_tie_gap) {
        auto const inverse = inverted_frame();
        add_zierer_framed_box(beam_options, inverse, frame, frame_point(0.32f, -0.0f, -0.03f),
                              second_range_frame, frame_point(-0.28f, -0.0f, 0.03f), NARROW_RANGE_BEAM_SIZE);
    }
}

void TrackMeshContext::add_zierer_escape_caps(BoxBeamOption beam_options) const {
    if (at_first_step && first_range_type == TrackAttachmentType::rail_connector_tie_gap) {
        auto const inverse = inverted_frame();
        add_zierer_framed_box(beam_options, inverse, first_range_frame, frame_point(0.37f, 0.0f, 0.0f), frame,
                              frame_point(-0.35f, 0.0f, 0.0f), THIN_BEAM_SIZE);
        add_zierer_tube(inverse, first_range_frame, frame_point(-0.305f, -0.09f, -0.06f), frame,
                        frame_point(-0.03f, -0.75f, 0.1f), UPWARD_VECTOR, BACKWARD_VECTOR, TUBE_RADIUS);
        add_zierer_tube(inverse, first_range_frame, frame_point(0.305f, -0.09f, -0.06f), frame,
                        frame_point(0.03f, -0.75f, 0.1f), UPWARD_VECTOR, BACKWARD_VECTOR, TUBE_RADIUS);
    }
    if (at_last_step && second_range_type == TrackAttachmentType::rail_connector_tie_gap) {
        auto const inverse = inverted_frame();
        add_zierer_framed_box(beam_options, inverse, frame, frame_point(0.35f, 0.0f, 0.0f), second_range_frame,
                              frame_point(-0.37f, 0.0f, 0.0f), THIN_BEAM_SIZE);
        add_zierer_tube(inverse, second_range_frame, frame_point(-0.305f, -0.09f, 0.06f), frame,
                        frame_point(-0.03f, -0.75f, -0.1f), UPWARD_VECTOR, BACKWARD_VECTOR, TUBE_RADIUS);
        add_zierer_tube(inverse, second_range_frame, frame_point(0.305f, -0.09f, 0.06f), frame,
                        frame_point(0.03f, -0.75f, -0.1f), UPWARD_VECTOR, BACKWARD_VECTOR, TUBE_RADIUS);
    }
}

void TrackMeshContext::add_zierer_escape_wide_middle_beams(BoxBeamOption beam_options) const {
    add_zierer_box(beam_options, frame_point(0.45f, 0.0f, 0.0f), frame_point(-0.45f, 0.0f, 0.0f), WIDE_MIDDLE_BEAM_SIZE, WIDE_MIDDLE_BEAM_SIZE);
    add_zierer_box(beam_options, frame_point(0.34f, 0.0f, 0.0f), frame_point(0.0f, -0.779f, 0.0f), WIDE_SIDE_BEAM_SIZE, WIDE_SIDE_BEAM_SIZE);
    add_zierer_box(beam_options, frame_point(-0.34f, 0.0f, 0.0f), frame_point(0.0f, -0.779f, 0.0f), WIDE_SIDE_BEAM_SIZE, WIDE_SIDE_BEAM_SIZE);
}

void TrackMeshContext::add_zierer_escape_wide_odd_step(BoxBeamOption beam_options) const {
    auto const second_to_last_step = step_index == step_count - 2;
    bool reversed;
    TrackAttachmentType effective_first_type;
    if (second_range_type == TrackAttachmentType::none && second_to_last_step) {
        reversed = false;
        effective_first_type = first_range_type;
    } else if (first_range_type == TrackAttachmentType::rail_connector_tie_gap) {
        reversed = (static_cast<std::uint32_t>(step_index) & SIGN_AND_LOW_BITS) == 3;
        effective_first_type = TrackAttachmentType::rail_connector_tie_gap;
    } else {
        reversed = (static_cast<std::uint32_t>(step_index) & SIGN_AND_LOW_BITS) == 1;
        effective_first_type = first_range_type;
    }
    auto const first_step_closed = step_index == 1 && effective_first_type == TrackAttachmentType::none;
    auto const last_step_closed = step_index == step_count - 2 && second_range_type == TrackAttachmentType::none;
    auto const closing = first_step_closed || last_step_closed;
    auto const inverse = inverted_frame();
    auto const spread = closing ? 0.25f : 0.3f;
    auto const lift = closing ? 0.12f : 0.0f;
    add_zierer_box(beam_options, transformed_point(inverse, transformed_point(start_frame, frame_point(0.35f, 0.0f, 0.0f))),
                   transformed_point(inverse, transformed_point(end_frame, frame_point(-0.35f, 0.0f, 0.0f))), THIN_BEAM_SIZE, THIN_BEAM_SIZE);
    auto const negated_spread = -spread;
    auto const sunk_lift = reversed ? -lift : lift;
    if (reversed) {
        add_zierer_tube(inverse, start_frame, {.x = negated_spread, .y = INNER_Y, .z = sunk_lift}, end_frame, frame_point(-0.018f, -0.779f, 0.08f),
                        UPWARD_VECTOR, BACKWARD_VECTOR, TUBE_RADIUS);
        add_zierer_tube(inverse, start_frame, {.x = spread, .y = INNER_Y, .z = sunk_lift}, end_frame, frame_point(0.018f, -0.779f, 0.08f), UPWARD_VECTOR,
                        BACKWARD_VECTOR, TUBE_RADIUS);
        return;
    }
    add_zierer_tube(inverse, end_frame, {.x = negated_spread, .y = INNER_Y, .z = sunk_lift}, start_frame, frame_point(-0.018f, -0.779f, -0.08f),
                    DOWNWARD_VECTOR, BACKWARD_VECTOR, TUBE_RADIUS);
    add_zierer_tube(inverse, end_frame, {.x = spread, .y = INNER_Y, .z = sunk_lift}, start_frame, frame_point(0.018f, -0.779f, -0.08f), DOWNWARD_VECTOR,
                    BACKWARD_VECTOR, TUBE_RADIUS);
}

void TrackMeshContext::add_zierer_escape_wide_end_beams(BoxBeamOption beam_options) const {
    add_zierer_box(beam_options, frame_point(0.285f, 0.0f, -0.08f), frame_point(0.0f, -0.779f, -0.08f), WIDE_END_BEAM_WIDTH, WIDE_END_BEAM_HEIGHT);
    add_zierer_box(beam_options, frame_point(-0.285f, 0.0f, -0.08f), frame_point(0.0f, -0.779f, -0.08f), WIDE_END_BEAM_WIDTH, WIDE_END_BEAM_HEIGHT);
}

void TrackMeshContext::add_zierer_force_beam(Frame const& inverse, Frame const& from_frame, Point const& from_point, Frame const& to_frame,
                                             Point const& to_point) const {
    auto from = transformed_point(from_frame, from_point);
    auto to = transformed_point(to_frame, to_point);
    from = transformed_point(inverse, from);
    to = transformed_point(inverse, to);
    auto* const material = output->tie_material();
    add_context_tube(material, &from, &to, true, &UPWARD_VECTOR, true, &DOWNWARD_VECTOR, 0.03015f);
}

void TrackMeshContext::add_zierer_force_beam_pair(Frame const& inverse, Frame const& from_frame, Point const& first_from, Point const& second_from,
                                                  Frame const& to_frame, Point const& first_to, Point const& second_to) const {
    add_zierer_force_beam(inverse, from_frame, first_from, to_frame, first_to);
    add_zierer_force_beam(inverse, from_frame, second_from, to_frame, second_to);
}

void TrackMeshContext::add_zierer_tower_wide_tie_beams(BoxBeamOption beam_options) const {
    add_zierer_box(beam_options, frame_point(0.47f, 0.0f, -0.06f), frame_point(0.0f, -1.04f, -0.06f), THIN_BEAM_SIZE, THIN_BEAM_SIZE);
    add_zierer_box(beam_options, frame_point(-0.47f, 0.0f, -0.06f), frame_point(0.0f, -1.04f, -0.06f), THIN_BEAM_SIZE, THIN_BEAM_SIZE);
}
}
