#include "nolimits/track.hpp"

#include "nolimits/nativemethods/native_methods.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_listener.hpp"
#include "nolimits/train.hpp"

#include <array>

namespace nolimits {
namespace {
struct UnlockSpinTriggerListener : TrackTriggerListener {
    void bogie_passed(NLTrackTrigger const*, NLTrain* train, std::int32_t gear_index, std::int32_t, std::int32_t bogie_index, std::int32_t) override {
        if (bogie_index == 0) {
            train->control(TrainControl::unlock_spin, gear_index);
        }
    }
};

struct LockSpinTriggerListener : TrackTriggerListener {
    void bogie_passed(NLTrackTrigger const*, NLTrain* train, std::int32_t gear_index, std::int32_t, std::int32_t bogie_index, std::int32_t) override {
        if (bogie_index == 0) {
            train->control(TrainControl::lock_spin, gear_index);
        }
    }
};

struct UnlockSwingTriggerListener : TrackTriggerListener {
    void bogie_passed(NLTrackTrigger const*, NLTrain* train, std::int32_t gear_index, std::int32_t, std::int32_t bogie_index, std::int32_t) override {
        if (bogie_index == 0) {
            train->control(TrainControl::unlock_swing, gear_index);
        }
    }
};

struct LockSwingTriggerListener : TrackTriggerListener {
    void bogie_passed(NLTrackTrigger const*, NLTrain* train, std::int32_t gear_index, std::int32_t, std::int32_t bogie_index, std::int32_t) override {
        if (bogie_index == 0) {
            train->control(TrainControl::lock_swing, gear_index);
        }
    }
};

UnlockSpinTriggerListener unlock_spin_trigger_listener;
LockSpinTriggerListener lock_spin_trigger_listener;
UnlockSwingTriggerListener unlock_swing_trigger_listener;
LockSwingTriggerListener lock_swing_trigger_listener;
}

std::array<TrackTriggerListener*, 4> track_trigger_type_listeners() {
    return {&unlock_spin_trigger_listener, &lock_spin_trigger_listener, &unlock_swing_trigger_listener, &lock_swing_trigger_listener};
}
}
