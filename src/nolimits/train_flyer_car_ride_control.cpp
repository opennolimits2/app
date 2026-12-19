#include "nolimits/train_flyer_car_ride_control.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/ride_control_button.hpp"
#include "nolimits/ride_control_lamp_button.hpp"
#include "nolimits/train.hpp"
#include "nolimits/train_ride_control.hpp"

#include <cstdint>

namespace nolimits {
void TrainFlyerCarRideControl::button_pressed(std::int32_t button) {
    if (button != 0) {
        return;
    }
    train->control(train->flyer_position == 1.0f ? TrainControl::untilt_flyer : TrainControl::tilt_flyer, 0.0);
    lamp_button.button.flash_pressed();
}

TrainFlyerCarRideControl::TrainFlyerCarRideControl(NLTrain* new_train) : TrainRideControl(new_train) {}

TrainFlyerCarRideControl::~TrainFlyerCarRideControl() = default;
}
