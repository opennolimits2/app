#pragma once

#include "engine/matrix.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/track_sample_consumer.hpp"
#include "nolimits/track_sample_visitors.hpp"

namespace nolimits {
struct AccelerationExtentsConsumer : TrackSampleConsumer {
    double minimum_lateral = 1000.0;
    double minimum_vertical = 1000.0;
    double upper_marker = 1000.0;
    double maximum_lateral = -1000.0;
    double maximum_vertical = -1000.0;
    double lower_marker = -1000.0;

    void consume(TrackSampleValues const* values, engine::Matrix4x3rm<double> const* frame) override;
};
}
