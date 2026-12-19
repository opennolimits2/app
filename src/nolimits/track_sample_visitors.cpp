#include "nolimits/track_sample_visitors.hpp"

#include "nolimits/curvature.hpp"
#include "nolimits/curvature_sample_producer.hpp"
#include "nolimits/speed_sample_producer.hpp"

namespace nolimits {
namespace {
constexpr auto EPSILON = 0x1p-22;

}

TrackSampleValues SpeedSampleProducer::produce(Track const* track, engine::Matrix4x3rm<double> const*, engine::Matrix4x3rm<double> const*,
                                               engine::Matrix4x3rm<double> const*, double, double position, double step_length) const {
    TrackSampleValues values;
    if (step_length < EPSILON) {
        values.speed = 0;
        values.ride_time = 0;
        values.lateral_acceleration = 0;
        values.vertical_acceleration = 0;
        values.curvature = {};
        return values;
    }
    values.speed = track->speed_at_position(position);
    return values;
}

TrackSampleValues CurvatureSampleProducer::produce(Track const* track, engine::Matrix4x3rm<double> const* previous,
                                                   engine::Matrix4x3rm<double> const* current, engine::Matrix4x3rm<double> const* next, double,
                                                   double position, double step_length) const {
    TrackSampleValues values;
    double speed;
    if (step_length < EPSILON) {
        values.speed = 0;
        values.ride_time = 0;
        values.lateral_acceleration = 0;
        values.vertical_acceleration = 0;
        values.curvature = {};
        speed = 0;
    } else {
        speed = track->speed_at_position(position);
        values.speed = speed;
    }
    auto const curvature = curvature_between(*previous, *next, step_length + step_length);
    auto const acceleration = curvature_acceleration(curvature, *current, speed);
    values.lateral_acceleration = acceleration.x;
    values.vertical_acceleration = acceleration.y;
    return values;
}

}
