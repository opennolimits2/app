#include "nolimits/train_harness_ride_control.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/ride_control_button.hpp"
#include "nolimits/ride_control_lamp_button.hpp"
#include "nolimits/train.hpp"
#include "nolimits/train_ride_control.hpp"

#include <cstdint>

namespace nolimits {
void TrainHarnessRideControl::button_pressed(std::int32_t button) {
    if (button != 0) {
        return;
    }
    auto command = TrainControl::close_harness;
    if (train->harness_position == 0.0f) {
        command = train->harness_motion == HarnessMotion::opening ? TrainControl::close_harness : TrainControl::open_harness;
    }
    train->control(command, 0.0);
    lamp_button.button.flash_pressed();
}

TrainHarnessRideControl::TrainHarnessRideControl(NLTrain* new_train) : TrainRideControl(new_train) {}

TrainHarnessRideControl::~TrainHarnessRideControl() = default;
}
