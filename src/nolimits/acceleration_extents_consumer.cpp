#include "nolimits/acceleration_extents_consumer.hpp"

#include "nolimits/track_sample_visitors.hpp"

namespace nolimits {
void AccelerationExtentsConsumer::consume(TrackSampleValues const* values, engine::Matrix4x3rm<double> const*) {
    maximum_lateral = maximum_lateral < values->lateral_acceleration ? values->lateral_acceleration : maximum_lateral;
    minimum_lateral = values->lateral_acceleration < minimum_lateral ? values->lateral_acceleration : minimum_lateral;
    maximum_vertical = maximum_vertical < values->vertical_acceleration ? values->vertical_acceleration : maximum_vertical;
    minimum_vertical = values->vertical_acceleration < minimum_vertical ? values->vertical_acceleration : minimum_vertical;
}
}
