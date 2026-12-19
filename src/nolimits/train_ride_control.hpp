#pragma once

#include "nolimits/ride_control.hpp"

namespace nolimits {
struct NLTrain;

struct TrainRideControl : RideControl {
    NLTrain* train = nullptr;

    explicit TrainRideControl(NLTrain* new_train) : RideControl(RideControlCategory::train), train(new_train) {}
};
}
