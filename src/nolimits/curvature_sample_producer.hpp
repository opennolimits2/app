#pragma once

#include "engine/matrix.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/track_sample_visitors.hpp"

namespace nolimits {
struct CurvatureSampleProducer : NLCoaster::CombSplineGenerator {
    TrackSampleValues produce(Track const* track, engine::Matrix4x3rm<double> const* previous, engine::Matrix4x3rm<double> const* current,
                              engine::Matrix4x3rm<double> const* next, double track_length, double position, double step_length) const override;
};
}
