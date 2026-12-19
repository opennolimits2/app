#pragma once

#include "engine/matrix.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/track_sample_visitors.hpp"

namespace nolimits {
struct TrackSampleConsumer {
    virtual ~TrackSampleConsumer() = default;
    virtual void consume(TrackSampleValues const* values, engine::Matrix4x3rm<double> const* frame) = 0;
};
}
