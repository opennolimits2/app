#pragma once

#include "engine/matrix.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/track_sample_consumer.hpp"
#include "nolimits/track_sample_visitors.hpp"

namespace nolimits {
struct MaximumSpeedConsumer : TrackSampleConsumer {
    double maximum = 0;

    void consume(TrackSampleValues const* values, engine::Matrix4x3rm<double> const* frame) override;
};
}
