#include "nolimits/comb_spline.hpp"

#include "nolimits/base_track.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_radius_comb_spline_generator.hpp"
#include "nolimits/coaster_time_comb_spline_generator.hpp"
#include "nolimits/curvature.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/track_position.hpp"

namespace nolimits {
namespace {
constexpr auto EPSILON = 0x1p-22;

}

TrackSampleValues CoasterRadiusCombSplineGenerator::produce(Track const* track, engine::Matrix4x3rm<double> const* previous,
                                                              engine::Matrix4x3rm<double> const*, engine::Matrix4x3rm<double> const* next, double, double,
                                                              double step_length) const {
    TrackSampleValues values;
    auto const* const special_track = track->special_track();
    if (!(step_length < EPSILON) && special_track == nullptr) {
        values.curvature = curvature_between(*previous, *next, step_length + step_length);
        return values;
    }
    values.speed = 0;
    values.ride_time = 0;
    values.lateral_acceleration = 0;
    values.vertical_acceleration = 0;
    values.curvature = {};
    return values;
}

TrackSampleValues CoasterTimeCombSplineGenerator::produce(Track const* track, engine::Matrix4x3rm<double> const*, engine::Matrix4x3rm<double> const*,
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
    auto const* const base_track = track->base_track;
    if (base_track == nullptr) {
        values.ride_time = 0;
        return values;
    }
    auto const coord = track->step_coord_from_distance(TrackTrace::heartline, position);
    values.ride_time = base_track->ride_time_at(coord);
    return values;
}

}
