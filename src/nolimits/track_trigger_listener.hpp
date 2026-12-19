#pragma once

#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"

#include <cstdint>

namespace nolimits {
struct NLTrackTrigger;

struct TrackTriggerListener {
    virtual ~TrackTriggerListener() = default;
    virtual void bogie_passed(NLTrackTrigger const* trigger, NLTrain* train, std::int32_t gear_index, std::int32_t gear_count, std::int32_t bogie_index,
                              std::int32_t bogie_count);
    virtual void train_entered(NLTrackTrigger const* trigger, NLTrain* train);
    virtual void train_left(NLTrackTrigger const* trigger, NLTrain* train);
};
}
