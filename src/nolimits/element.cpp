#include "nolimits/element.hpp"

#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "engine/job_state.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/quaternion.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/command.hpp"
#include "nolimits/command_receiver.hpp"
#include "nolimits/commands/add_element_command.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/element_frame.hpp"
#include "nolimits/element_vertex.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/track.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace nolimits {

namespace {
constexpr std::size_t MINIMUM_REFINEMENT_COUNT = 5;
constexpr std::size_t MINIMUM_REFINEMENT_SPAN = 3;
constexpr auto DIRECTION_LENGTH_LIMIT = 0x1p-22;
constexpr auto NEIGHBOUR_RATIO = 2.35;

}

namespace {

ElementVertex element_vertex(engine::Vector3<double> const& position) {
    return {.position = {.x = position.x, .y = position.y, .z = position.z, .w = 1.0}, .strict = false};
}

ElementRollPoint element_roll_point(double fraction, double accumulated_roll, RollAngle const& reference_roll) {
    ElementRollPoint point;
    point.fraction = fraction;
    point.accumulated_roll = accumulated_roll;
    point.reference_roll = reference_roll;
    point.strict = false;
    return point;
}

double clamp_target_count(double requested, std::uint32_t frame_count) {
    auto target = 2.0;
    if (!(requested < 2.0)) {
        target = requested;
        auto const limit = static_cast<double>(static_cast<std::int32_t>(frame_count));
        if (requested > limit) {
            target = limit;
        }
    }
    return target;
}

void swap_rotation_axes(engine::Matrix4x4<double>& matrix) {
    auto& columns = matrix.columns;
    auto const first_y = columns[0].y;
    auto const first_z = columns[0].z;
    auto const second_x = columns[1].x;
    auto const second_z = columns[1].z;
    auto const third_x = columns[2].x;
    auto const third_y = columns[2].y;
    columns[2].x = first_z;
    columns[2].y = second_z;
    columns[0].y = second_x;
    columns[0].z = third_x;
    columns[1].x = first_y;
    columns[1].z = third_y;
    columns[0].w = 0.0;
    columns[1].w = 0.0;
    columns[2].w = 0.0;
    columns[3].x = 0.0;
    columns[3].y = 0.0;
    columns[3].z = 0.0;
    columns[3].w = 1.0;
}

double orient_frames(std::vector<ElementFrame>& frames) {
    auto const count = frames.size();
    auto total_length = 0.0;
    engine::Vector3<double> previous_position;
    engine::Vector3<double> direction;
    engine::Quaternion<double> orientation;
    auto previous_angle = 0.0;
    for (std::size_t index = 0; index != count; ++index) {
        auto* const base = frames.data();
        auto& frame = base[index];
        auto const position = frame.position();
        if (index == 0) {
            frame.segment_length = 0.0;
            orientation.set_from_matrix(frame.frame);
            frame.roll = 0.0;
            direction = engine::normalized(frames[1].position() - frames[0].position());
            previous_angle = 0.0;
            previous_position = position;
            continue;
        }
        auto const segment_length = engine::propagating_maximum(engine::length(previous_position - position), DIRECTION_LENGTH_LIMIT);
        frame.segment_length = segment_length;
        auto next_position = position;
        if (static_cast<std::int64_t>(index + 1) < static_cast<std::int64_t>(count)) {
            next_position = base[index + 1].position();
        }
        auto const tangent = engine::normalized(next_position - base[index - 1].position());
        auto const cross = engine::fused_cross(direction, tangent);
        auto const cross_length = engine::length(cross);
        if (cross_length >= DIRECTION_LENGTH_LIMIT) {
            auto const axis = cross * (1.0 / cross_length);
            auto const half_angle = engine::angle_between<double>(direction, tangent, true) * 0.5;
            auto const sine = std::sin(half_angle);
            auto const cosine = std::cos(half_angle);
            engine::Quaternion<double> const rotation{.x = axis.x * sine, .y = axis.y * sine, .z = axis.z * sine, .w = cosine};
            auto product = rotation.product(orientation);
            product.normalize();
            engine::Matrix4x4<double> matrix;
            product.to_matrix4x4(matrix);
            swap_rotation_axes(matrix);
            engine::Vector3<double> const up = {.x = frame.frame.rows[0][1], .y = frame.frame.rows[1][1], .z = frame.frame.rows[2][1]};
            auto const rotated = matrix.rotate_vector(up);
            auto const negated_angle = -std::atan2(rotated.x, rotated.y);
            frame.roll = base[index - 1].roll + engine::radians_difference(negated_angle, previous_angle);
            orientation = product;
            direction = tangent;
            previous_angle = negated_angle;
        } else {
            frame.roll = base[index - 1].roll;
        }
        total_length += segment_length;
        previous_position = position;
    }
    return total_length;
}

void refine_vertices(std::vector<ElementVertex>& vertices, double tolerance) {
    for (;;) {
        auto const size = vertices.size();
        if (size < MINIMUM_REFINEMENT_COUNT) {
            return;
        }
        auto const last_inner = size - 2;
        if (last_inner < MINIMUM_REFINEMENT_SPAN) {
            return;
        }
        auto more = true;
        auto restart = false;
        for (std::size_t index = 4; index != size; ++index) {
            auto const p0 = vertices[index - 4].spatial_position();
            auto const p1 = vertices[index - 3].spatial_position();
            auto const p2 = vertices[index - 2].spatial_position();
            auto const p3 = vertices[index - 1].spatial_position();
            auto const p4 = vertices[index].spatial_position();
            auto const first = engine::propagating_maximum(engine::length(p0 - p1), DIRECTION_LENGTH_LIMIT);
            auto const second = engine::propagating_maximum(engine::length(p1 - p2), DIRECTION_LENGTH_LIMIT);
            auto const third = engine::propagating_maximum(engine::length(p2 - p3), DIRECTION_LENGTH_LIMIT);
            auto const fourth = engine::propagating_maximum(engine::length(p3 - p4), DIRECTION_LENGTH_LIMIT);
            auto const middle_span = second + third;
            auto const first_limit = first * NEIGHBOUR_RATIO;
            auto const fourth_limit = fourth * NEIGHBOUR_RATIO;
            if (middle_span <= 10.0 && middle_span <= first_limit && middle_span <= fourth_limit) {
                engine::Spline::ControlPoints<double> const points = {p0, p1, p3, p4};
                auto const fraction = second / middle_span;
                engine::Vector3<double> tangent_at_second;
                engine::Vector3<double> tangent_at_third;
                engine::Spline::estimate_bisector_tangents(points, tangent_at_second, tangent_at_third);
                engine::Vector3<double> interpolated;
                engine::Spline::interpolate_hermite_vector<double>(fraction, points[1], points[2], tangent_at_second, tangent_at_third,
                                                                 interpolated);
                if (engine::length(interpolated - p2) < tolerance) {
                    vertices.erase(vertices.begin() + static_cast<std::ptrdiff_t>(index - 2));
                    restart = more;
                    break;
                }
            }
            more = (index - 1) < last_inner;
        }
        if (!restart) {
            return;
        }
    }
}

void fit_vertices(std::vector<ElementVertex>& vertices, engine::Vector3<double> const& start_front,
                  engine::Vector3<double> const& end_front) {
    auto const vertex_total = vertices.size();
    ASSERT(vertex_total > 1);
    ASSERT(vertex_total < std::size_t((INT32_MAX - 1 - 3) / 3));
    auto const vertex_count = static_cast<std::uint32_t>(vertex_total);
    auto const control_point_count = vertex_count + 2;
    auto knots = std::make_unique<double[]>(vertex_total);
    auto control_values = std::make_unique<double[]>(static_cast<std::uint32_t>(control_point_count * 3));
    knots[0] = 0.0;
    auto length = 0.0;
    for (std::size_t index = 1; index != vertex_total; ++index) {
        length += engine::length(vertices[index].spatial_position() - vertices[index - 1].spatial_position());
        knots[index] = length;
    }
    engine::Spline::build_interpolating_spline_control_points(3, static_cast<std::int32_t>(vertex_count - 1), knots.get(),
                                                            vertices.data(), static_cast<std::int32_t>(sizeof(ElementVertex)), 0, &start_front.x, 0, &end_front.x,
                                                            control_values.get());
    knots.reset();
    vertices.clear();
    vertices.reserve(static_cast<std::size_t>(control_point_count));
    if (static_cast<std::int32_t>(vertex_count) >= -1) {
        auto const emitted = static_cast<std::int32_t>(control_point_count) > 1 ? control_point_count : 1u;
        for (std::uint32_t index = 0; index != emitted; ++index) {
            auto const* const values = control_values.get() + static_cast<std::size_t>(index) * 3;
            vertices.push_back(element_vertex({.x = values[0], .y = values[1], .z = values[2]}));
        }
    }
}

void refine_roll_points(std::vector<ElementRollPoint>& roll_points, double total_length) {
    auto const span_limit = total_length / 3.0;
    for (;;) {
        auto const size = roll_points.size();
        if (size < MINIMUM_REFINEMENT_COUNT) {
            return;
        }
        auto const last_inner = size - 2;
        if (last_inner < MINIMUM_REFINEMENT_SPAN) {
            return;
        }
        auto more = true;
        auto restart = false;
        for (std::size_t index = 4; index != size; ++index) {
            auto const& before_first = roll_points[index - 4];
            auto const& first = roll_points[index - 3];
            auto const& removed = roll_points[index - 2];
            auto const& third = roll_points[index - 1];
            auto const& last = roll_points[index];
            auto const span = total_length * (third.fraction - first.fraction);
            if (span <= span_limit && span <= 25.0) {
                auto const first_gap = engine::propagating_maximum(removed.fraction - first.fraction, DIRECTION_LENGTH_LIMIT);
                auto const last_gap = engine::propagating_maximum(last.fraction - third.fraction, DIRECTION_LENGTH_LIMIT);
                auto const middle_gap = engine::propagating_maximum(third.fraction - removed.fraction, DIRECTION_LENGTH_LIMIT);
                auto const before_gap = engine::propagating_maximum(first.fraction - before_first.fraction, DIRECTION_LENGTH_LIMIT);
                auto const second_knot = before_gap + 0.0;
                auto const third_knot = (first_gap + middle_gap) + second_knot;
                auto const fourth_knot = last_gap + third_knot;
                std::array<double, 4> const knots = {0.0, second_knot, third_knot, fourth_knot};
                std::array<double, 4> const values = {before_first.accumulated_roll, first.accumulated_roll, third.accumulated_roll,
                                                      last.accumulated_roll};
                if (std::fabs(values[1] - values[0]) <= engine::radians(72.0) && std::fabs(values[2] - values[1]) <= engine::radians(72.0) &&
                    std::fabs(values[3] - values[2]) <= engine::radians(72.0)) {
                    std::array<engine::Spline::CubicPolynomial, 3> polynomials;
                    engine::Spline::build_interpolating_spline(3, knots.data(), values.data(), 0, 0, polynomials.data(), 0.0, 0.0);
                    auto const evaluated =
                        engine::Spline::evaluate_interpolating_spline(3, knots.data(), polynomials.data(), first_gap + (knots[0] + knots[1]));
                    if (std::fabs(evaluated - removed.accumulated_roll) <= 0.0008) {
                        roll_points.erase(roll_points.begin() + static_cast<std::ptrdiff_t>(index - 2));
                        restart = more;
                        break;
                    }
                }
            }
            more = (index - 1) < last_inner;
        }
        if (!restart) {
            return;
        }
    }
}
}

double build_element_track_data(std::vector<ElementFrame>& frames, std::vector<ElementVertex>& vertices,
                                std::vector<ElementRollPoint>& roll_points, double spacing) {
    vertices.clear();
    roll_points.clear();
    auto const count = frames.size();
    if (count < 2) {
        return 0.0;
    }
    ASSERT(count < std::size_t(INT32_MAX));
    auto const frame_count = static_cast<std::uint32_t>(count);
    auto total_length = 0.0;
    if (frame_count != 0) {
        total_length = orient_frames(frames);
    }
    auto const& first_frame = frames.front();
    auto const& last_frame = frames.back();
    engine::Vector3<double> const start_front = {.x = -first_frame.frame.rows[0][2], .y = -first_frame.frame.rows[1][2],
                                               .z = -first_frame.frame.rows[2][2]};
    engine::Vector3<double> const end_front = {.x = -last_frame.frame.rows[0][2], .y = -last_frame.frame.rows[1][2],
                                             .z = -last_frame.frame.rows[2][2]};
    auto const vertex_target = clamp_target_count(std::ceil(total_length / spacing + 1.0), frame_count);
    vertices.push_back(element_vertex(first_frame.position()));
    auto const interior_end = static_cast<std::int64_t>(static_cast<std::int32_t>(frame_count)) - 1;
    if (static_cast<std::int32_t>(frame_count) >= 3) {
        auto const step = engine::propagating_maximum(total_length / (vertex_target + -1.0), DIRECTION_LENGTH_LIMIT);
        auto const threshold = step * -0.5 + total_length;
        auto cumulative = 0.0;
        auto running = 0.0;
        for (std::int64_t index = 1; index != interior_end; ++index) {
            auto const& frame = frames[index];
            cumulative += frame.segment_length;
            running += frame.segment_length;
            if (running >= step && cumulative < threshold) {
                vertices.push_back(element_vertex(frame.position()));
                running -= step;
            }
        }
    }
    vertices.push_back(element_vertex(frames.back().position()));
    auto const quarter_length = total_length * 0.25;
    auto const roll_target = clamp_target_count(std::ceil(quarter_length + 1.0), frame_count);
    roll_points.push_back(element_roll_point(0.0, first_frame.roll, roll_angle(first_frame.frame, VerticalTolerance::degrees_45)));
    if (static_cast<std::int32_t>(frame_count) >= 3) {
        auto const step = engine::propagating_maximum(total_length / (roll_target + -1.0), DIRECTION_LENGTH_LIMIT);
        auto const threshold = step * -0.5 + total_length;
        auto cumulative = 0.0;
        auto running = 0.0;
        for (std::int64_t index = 1; index != interior_end; ++index) {
            auto const& frame = frames[index];
            cumulative += frame.segment_length;
            running += frame.segment_length;
            if (running >= step && cumulative < threshold) {
                auto const reference = roll_angle(frame.frame, VerticalTolerance::degrees_45);
                roll_points.push_back(element_roll_point(cumulative / total_length, frame.roll, reference));
                running -= step;
            }
        }
    }
    roll_points.push_back(element_roll_point(1.0, frames.back().roll, roll_angle(frames.back().frame, VerticalTolerance::degrees_45)));
    refine_vertices(vertices, spacing * 0.0075);
    fit_vertices(vertices, start_front, end_front);
    refine_roll_points(roll_points, total_length);
    return total_length;
}

Element::Element() = default;

Element::~Element() = default;

void Element::begin_edit(Editor* editor) {
    if (editing != 0) {
        engine::Tools::intern_error("element already init'd");
    }
    if (editor == nullptr) {
        previous_tool_mode = EditorToolMode::select_modify;
        editing = 1;
        return;
    }
    if (auto* const park = editor->park.get()) {
        previous_recording = park->recording;
        park->recording = 1;
    }
    previous_tool_mode = editor->tool_mode;
    if (previous_tool_mode != EditorToolMode::element_editing) {
        editor->set_tool_mode(EditorToolMode::element_editing);
    }
    editing = 1;
}

void Element::end_edit(Editor* editor) {
    if (editing == 0) {
        engine::Tools::intern_error("element not init'd");
    }
    undo_held_command(editor);
    if (editor != nullptr) {
        if (auto* const park = editor->park.get()) {
            park->recording = previous_recording;
        }
        editor->set_tool_mode(previous_tool_mode);
    }
    editing = 0;
}

void Element::undo_held_command(Editor* editor) {
    if (held_object == nullptr) {
        return;
    }
    auto const held = std::move(held_object);
    if (editor != nullptr) {
        if (auto* const park = editor->park.get()) {
            engine::JobState job;
            park->undo_until(&job, held.get());
            park->clear_redo();
        }
    }
}

void Element::add_track(Editor* editor, NLCoaster* coaster, CustomTrack* attach_track, bool keeps_selection,
                          ElementTrackData const* data, double trigger_fraction, NLCommand* trailing, bool adds_trigger_point) {
    undo_held_command(editor);
    if (editor == nullptr) {
        return;
    }
    auto* const park = editor->park.get();
    if (park == nullptr) {
        return;
    }
    if (keeps_selection) {
        held_object = create_undo_marker_command();
        engine::JobState job;
        park->execute(&job, held_object.get());
    }
    auto const coaster_index = park->coaster_index(coaster);
    auto const target_track_index = attach_track != nullptr ? coaster->index_of_custom_track(attach_track) : -1;
    auto command = AddElementCommand::create(park, coaster_index, target_track_index, keeps_selection, data, adds_trigger_point, trailing,
                                               trigger_fraction);
    engine::JobState job;
    park->execute(&job, command.get());
}
}
