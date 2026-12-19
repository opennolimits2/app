#include "nolimits/track_interval.hpp"

#include "engine/spline.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_vertex.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::array POINT_COMPONENTS = {&engine::Vector4<double>::x, &engine::Vector4<double>::y, &engine::Vector4<double>::z};

engine::Vector3<double> projected(double x, double y, double z, double w) {
    if (w != 1 && w >= engine::Spline::small_magnitude_bound) {
        return {.x = x / w, .y = y / w, .z = z / w};
    }
    return {.x = x, .y = y, .z = z};
}
}

engine::Vector3<double> TrackInterval::evaluate(double position) const {
    auto parameter = position;
    if (!(parameter_start == 0 && parameter_end == 1)) {
        if (position == 0) {
            parameter = parameter_start;
        } else if (position == 1) {
            parameter = parameter_end;
        } else {
            parameter = position * (parameter_end - parameter_start) + parameter_start;
        }
    }
    if (order == 3) {
        engine::Vector4<double> point;
        engine::Spline::evaluate_cubic_de_boor(homogeneous_control_points.data(), knots.data(), parameter, point);
        return projected(point.x, point.y, point.z, point.w);
    }
    if (order == 2) {
        auto component = [&](std::size_t index) {
            return engine::Spline::evaluate_de_boor<2>(&homogeneous_control_points[index].x, knots.data(), parameter);
        };
        return projected(component(0), component(1), component(2), component(3));
    }
    if (order == 1) {
        auto remaining = 1.0 - parameter;
        return {
            .x = control_points[0].x * remaining + parameter * control_points[1].x,
            .y = control_points[0].y * remaining + parameter * control_points[1].y,
            .z = control_points[0].z * remaining + parameter * control_points[1].z,
        };
    }
    return {};
}

void TrackInterval::prepare(std::int32_t interval_order) {
    order = interval_order;
    if (order == 2) {
        for (std::size_t point = 0; point < POINT_COMPONENTS.size(); ++point) {
            auto weight = weights[point];
            auto component = POINT_COMPONENTS[point];
            homogeneous_control_points[0].*component = control_points[point].x * weight;
            homogeneous_control_points[1].*component = weight * control_points[point].y;
            homogeneous_control_points[2].*component = weight * control_points[point].z;
            homogeneous_control_points[3].*component = weight;
        }
    } else if (order == 3) {
        for (std::size_t point = 0; point < homogeneous_control_points.size(); ++point) {
            auto weight = weights[point];
            homogeneous_control_points[point] = {
                .x = control_points[point].x * weight,
                .y = control_points[point].y * weight,
                .z = control_points[point].z * weight,
                .w = weight,
            };
        }
    }
    auto last_sample = static_cast<int>(normalized_arc_length.size()) - 1;
    auto accumulated = 0.0;
    engine::Vector3<double> previous;
    for (auto sample = 0; sample <= last_sample; ++sample) {
        auto position = static_cast<double>(sample) / last_sample;
        if (sample == 0) {
            position = 0;
        } else if (sample == last_sample) {
            position = 1;
        }
        auto point = evaluate(position);
        if (sample > 0) {
            accumulated = accumulated + engine::length(point - previous);
        }
        previous = point;
        normalized_arc_length[sample] = accumulated;
    }
    if (accumulated >= engine::Spline::small_magnitude_bound) {
        for (auto sample = 1; sample < last_sample; ++sample) {
            normalized_arc_length[sample] = normalized_arc_length[sample] / accumulated;
        }
        normalized_arc_length[last_sample] = 1;
    } else {
        std::fill(normalized_arc_length.begin() + 1, normalized_arc_length.end(), 0.0);
    }
    auto scaled_length = accumulated * 4;
    if (scaled_length >= 1024) {
        step_count = 1024;
    } else if (scaled_length <= 1) {
        step_count = 1;
    } else {
        step_count = StepCoord{.value = scaled_length}.rounded();
    }
}

double TrackInterval::invert_arc_length(double normalized_length) const {
    if (normalized_length <= 0) {
        return 0;
    }
    if (normalized_length >= 1) {
        return 1;
    }
    auto const first = std::lower_bound(normalized_arc_length.begin(), normalized_arc_length.end(), normalized_length);
    if (first == normalized_arc_length.begin()) {
        return 0;
    }
    if (first == normalized_arc_length.end()) {
        return 1;
    }
    auto sample = static_cast<double>(first - normalized_arc_length.begin() - 1);
    auto previous = *(first - 1);
    auto span = *first - previous;
    auto interpolated = (normalized_length - previous) / span + sample;
    auto last_sample = static_cast<double>(normalized_arc_length.size() - 1);
    return (span >= engine::Spline::small_magnitude_bound ? interpolated : sample) / last_sample;
}

void TrackInterval::take_vertex(std::size_t point, NLVertex const& vertex) {
    control_points[point] = vertex.position;
    weights[point] = vertex.weight;
}
}
