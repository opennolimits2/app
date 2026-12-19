#include "nolimits/train_lash_ride_control.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/ride_control_button.hpp"
#include "nolimits/ride_control_lamp_button.hpp"
#include "nolimits/train.hpp"
#include "nolimits/train_ride_control.hpp"

#include <cstdint>

namespace nolimits {
void TrainLashRideControl::button_pressed(std::int32_t button) {
    if (button != 0) {
        return;
    }
    train->control(static_cast<TrainControl>(train->lashed_to_track), 0.0);
    lamp_button.button.flash_pressed();
}

TrainLashRideControl::TrainLashRideControl(NLTrain* new_train) : TrainRideControl(new_train) {}

TrainLashRideControl::~TrainLashRideControl() = default;
}
