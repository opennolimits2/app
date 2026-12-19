#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/step_coord.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct TrackSampleValues {
    double speed;
    double ride_time;
    double lateral_acceleration;
    double vertical_acceleration;
    engine::Vector2<double> curvature;
};

struct NLCoaster::CombSplineGenerator {
    virtual ~CombSplineGenerator() = default;
    virtual TrackSampleValues produce(Track const* track, engine::Matrix4x3rm<double> const* previous, engine::Matrix4x3rm<double> const* current,
                                      engine::Matrix4x3rm<double> const* next, double track_length, double position, double step_length) const = 0;
};

}
