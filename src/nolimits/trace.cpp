#include "nolimits/trace.hpp"

#include "engine/allege.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/quaternion.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/step_point.hpp"
#include "nolimits/track_tools.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
std::int32_t clamped_step_index(std::int32_t index, std::int32_t last_index) {
    if (index <= 0) {
        return 0;
    }
    return index < last_index ? index : last_index;
}
}

double Trace::distance_at(StepCoord coord) const {
    auto count = static_cast<std::int32_t>(cumulative_length.size());
    if (count < 2) {
        return 0;
    }
    auto index = coord.floor();
    if (index < 0) {
        return 0;
    }
    auto fraction = coord.fraction();
    auto last_index = count - 1;
    auto lower = clamped_step_index(index, last_index);
    auto upper = clamped_step_index(index + 1, last_index);
    if (lower == upper) {
        fraction = 0;
    }
    return cumulative_length[lower] * (1.0 - fraction) + fraction * cumulative_length[upper];
}

StepCoord Trace::step_coord_from_distance(double distance, std::int32_t* step_index, double* step_fraction) const {
    auto count = static_cast<std::int32_t>(cumulative_length.size());
    if (count < 2) {
        if (step_index != nullptr) {
            *step_index = 0;
        }
        if (step_fraction != nullptr) {
            *step_fraction = 0;
        }
        return {};
    }
    auto clamped_distance = 0.0;
    if (distance > 0) {
        clamped_distance = std::min(total_length, distance);
    }
    auto lower = 0;
    auto upper = count;
    do {
        auto middle = lower + (upper - lower) / 2;
        if (clamped_distance < cumulative_length[middle]) {
            upper = middle;
        } else {
            lower = middle;
        }
    } while (upper - lower > 1);
    ASSERT(lower >= 0 && lower < count);
    auto fraction = 0.0;
    if (lower != count - 1) {
        auto start = cumulative_length[lower];
        auto span = cumulative_length[lower + 1] - start;
        if (span >= engine::Spline::small_magnitude_bound) {
            auto position = (clamped_distance - start) / span;
            if (position > 0) {
                fraction = std::fmin(position, 1.0);
            }
        }
    }
    if (step_index != nullptr) {
        *step_index = lower;
    }
    if (step_fraction != nullptr) {
        *step_fraction = fraction;
    }
    return {.value = fraction + static_cast<double>(lower)};
}

bool Trace::matrix_at(std::vector<StepPoint> const& step_points, bool closed_circuit, engine::Matrix4x3rm<double>& matrix,
                      StepCoord coord) const {
    auto const count = static_cast<std::int32_t>(cumulative_length.size());
    ASSERT(step_points.size() == static_cast<std::size_t>(count));
    if (count == 0) {
        matrix = engine::Matrix4x3rm<double>::identity();
        return false;
    }
    auto const last_index = count - 1;
    if (last_index == 0) {
        step_points[0].to_matrix(matrix);
        matrix.translate_locally_xy(planar_offset.x, planar_offset.y);
        return true;
    }
    auto const last = static_cast<double>(last_index);
    StepCoord clamped;
    if (coord.value > 0) {
        clamped.value = coord.value < last ? coord.value : last;
    }
    auto index = clamped.floor();
    auto fraction = clamped.fraction();
    if (index == last_index) {
        fraction = 1;
        --index;
    }
    auto point = [&](std::int32_t point_index) -> StepPoint const& {
        return step_points[static_cast<std::size_t>(point_index)];
    };
    std::array<engine::Quaternion<double>, 4> orientations;
    engine::Spline::ControlPoints<double> positions;
    auto missing_previous = false;
    auto missing_next = false;
    if (offset_is_zero) {
        auto take = [&](std::size_t slot, StepPoint const& step_point) {
            orientations[slot] = step_point.orientation;
            positions[slot] = step_point.position;
        };
        take(1, point(index));
        take(2, point(index + 1));
        if (index > 0) {
            take(0, point(index - 1));
        } else if (closed_circuit) {
            take(0, point(count - 2));
        } else {
            orientations[0] = orientations[1];
            positions[0] = positions[1];
            missing_previous = true;
        }
        if (index < count - 2) {
            take(3, point(index + 2));
        } else if (closed_circuit) {
            take(3, point(1));
        } else {
            orientations[3] = orientations[2];
            positions[3] = positions[2];
            missing_next = true;
        }
    } else {
        std::array<engine::Matrix4x3rm<double>, 4> frames;
        point(index).to_matrix(frames[1]);
        point(index + 1).to_matrix(frames[2]);
        if (index > 0) {
            point(index - 1).to_matrix(frames[0]);
        } else if (closed_circuit) {
            point(count - 2).to_matrix(frames[0]);
        } else {
            frames[0] = frames[1];
            missing_previous = true;
        }
        if (index < count - 2) {
            point(index + 2).to_matrix(frames[3]);
        } else if (closed_circuit) {
            point(1).to_matrix(frames[3]);
        } else {
            frames[3] = frames[2];
            missing_next = true;
        }
        std::array<engine::Vector3<double>, 4> ups;
        for (std::size_t slot = 0; slot < frames.size(); ++slot) {
            positions[slot] = frames[slot].transform_point_xy(planar_offset);
            ups[slot] = engine::normalized(up_direction(frames[slot]));
        }
        auto offset_position = [&](StepPoint const& step_point) {
            engine::Matrix4x3rm<double> frame;
            step_point.to_matrix(frame);
            return frame.transform_point_xy(planar_offset);
        };
        std::array<engine::Vector3<double>, 4> tangents;
        tangents[1] = missing_previous ? travel_direction(frames[1]) : positions[2] - positions[0];
        tangents[2] = missing_next ? travel_direction(frames[2]) : positions[3] - positions[1];
        if (index >= 2) {
            tangents[0] = positions[1] - offset_position(point(index - 2));
        } else if (closed_circuit && count >= 3) {
            tangents[0] = positions[1] - offset_position(point(count - 3));
        } else if (missing_previous) {
            tangents[0] = travel_direction(frames[1]);
        } else {
            tangents[0] = positions[1] - positions[0];
        }
        if (index < count - 3) {
            tangents[3] = offset_position(point(index + 3)) - positions[2];
        } else if (closed_circuit && count >= 3) {
            tangents[3] = offset_position(point(2)) - positions[2];
        } else if (missing_next) {
            tangents[3] = travel_direction(frames[2]);
        } else {
            tangents[3] = positions[3] - positions[2];
        }
        for (std::size_t slot = 0; slot < tangents.size(); ++slot) {
            auto const tangent = engine::normalized(tangents[slot]);
            auto const& up = ups[slot];
            auto const side = engine::normalized(engine::fused_cross(tangent, up));
            engine::Matrix4x3rm<double> const frame = {.rows = {{
                                                         {side.x, up.x, -tangent.x, 0},
                                                         {side.y, up.y, -tangent.y, 0},
                                                         {side.z, up.z, -tangent.z, 0},
                                                     }}};
            orientations[slot].set_from_matrix(frame);
        }
    }
    for (std::size_t slot = 1; slot < orientations.size(); ++slot) {
        auto& orientation = orientations[slot];
        if (engine::dot(orientations[slot - 1], orientation) < 0) {
            orientation = {.x = -orientation.x, .y = -orientation.y, .z = -orientation.z, .w = -orientation.w};
        }
    }
    engine::Quaternion<double> orientation;
    engine::Spline::interpolate_squad(fraction, orientations[0], orientations[1], orientations[2], orientations[3], orientation);
    engine::Vector3<double> position;
    if (missing_next || missing_previous) {
        position = positions[1] * (1 - fraction) + positions[2] * fraction;
    } else {
        engine::Vector3<double> tangent_at_from;
        engine::Vector3<double> tangent_at_to;
        engine::Spline::estimate_hermite_tangents(positions, tangent_at_from, tangent_at_to);
        engine::Spline::interpolate_hermite_vector(fraction, positions[1], positions[2], tangent_at_from, tangent_at_to, position);
    }
    orientation.to_matrix(matrix);
    matrix.rows[0][3] = position.x + matrix.rows[0][3];
    matrix.rows[1][3] = position.y + matrix.rows[1][3];
    matrix.rows[2][3] = position.z + matrix.rows[2][3];
    return true;
}

namespace {
constexpr std::int32_t BEZIER_LENGTH_MAXIMUM_DEPTH = 10;
}

void Trace::build(engine::Vector2<double> const& offset, std::size_t count, StepPoint const* step_points, bool closed_circuit) {
    planar_offset = offset;
    offset_is_zero = offset.x == 0 && offset.y == 0;
    cumulative_length.resize(count);
    total_length = 0;
    if (count == 0) {
        return;
    }
    cumulative_length[0] = 0;
    if (count == 1) {
        return;
    }
    engine::Matrix4x3rm<double> before_first;
    auto after_last_index = count - 1;
    if (closed_circuit) {
        step_points[count - 2].to_matrix(before_first);
        after_last_index = 1;
    } else {
        step_points[0].to_matrix(before_first);
    }
    engine::Matrix4x3rm<double> after_last;
    step_points[after_last_index].to_matrix(after_last);
    auto offset_position = [&](engine::Matrix4x3rm<double> const& frame) {
        if (offset_is_zero) {
            return engine::to_translation(frame);
        }
        return frame.transform_point_xy(offset);
    };
    auto step_position = [&](std::size_t index) {
        if (offset_is_zero) {
            return step_points[index].position;
        }
        engine::Matrix4x3rm<double> frame;
        step_points[index].to_matrix(frame);
        return frame.transform_point_xy(offset);
    };
    engine::Spline::ControlPoints<double> positions;
    positions[0] = offset_position(before_first);
    positions[1] = step_position(0);
    positions[2] = step_position(1);
    for (std::size_t index = 1;; ++index) {
        auto const next = index + 1;
        positions[3] = next < count ? step_position(next) : offset_position(after_last);
        engine::Vector3<double> tangent_at_from;
        engine::Vector3<double> tangent_at_to;
        engine::Spline::estimate_hermite_tangents(positions, tangent_at_from, tangent_at_to);
        engine::Spline::ControlPoints<double> bezier;
        engine::Spline::bezier_from_hermite(positions[1], positions[2], tangent_at_from, tangent_at_to, bezier);
        total_length = engine::Spline::estimate_cubic_bezier_length(bezier, BEZIER_LENGTH_MAXIMUM_DEPTH, 0, 0.001) + total_length;
        cumulative_length[index] = total_length;
        positions[0] = positions[1];
        positions[1] = positions[2];
        positions[2] = positions[3];
        if (next == count) {
            return;
        }
    }
}
}
