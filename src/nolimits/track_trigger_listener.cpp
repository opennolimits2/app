#include "nolimits/track_trigger_listener.hpp"

#include "nolimits/nativemethods/native_methods.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/train.hpp"

#include <cstdint>

namespace nolimits {
void TrackTriggerListener::bogie_passed(NLTrackTrigger const*, NLTrain*, std::int32_t, std::int32_t, std::int32_t, std::int32_t) {
}

void TrackTriggerListener::train_entered(NLTrackTrigger const*, NLTrain*) {
}

void TrackTriggerListener::train_left(NLTrackTrigger const*, NLTrain*) {
}
}
