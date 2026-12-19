#include "nolimits/maximum_speed_consumer.hpp"

#include "engine/scalar_math.hpp"
#include "nolimits/track_sample_visitors.hpp"

namespace nolimits {
void MaximumSpeedConsumer::consume(TrackSampleValues const* values, engine::Matrix4x3rm<double> const*) {
    auto const speed = engine::propagating_maximum(values->speed, 0.0);
    maximum = maximum < speed ? speed : maximum;
}
}
