#include "nolimits/train_speed_ride_control.hpp"

#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/play.hpp"
#include "nolimits/ride_control_button.hpp"
#include "nolimits/ride_control_lamp_button.hpp"
#include "nolimits/train.hpp"
#include "nolimits/train_ride_control.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
void TrainSpeedRideControl::update(std::uint32_t time, PlayEventList**) {
    auto const& owner = *train->owner_coaster;
    auto const* reason = owner.paused ? "Pause is activated" : "Coaster needs to be in Full Manual Mode";
    auto allowed = false;
    auto speed_enabled = false;
    if (!owner.paused && owner.block_mode == BlockMode::full_manual) {
        if (owner.running) {
            reason = nullptr;
            speed_enabled = train->target_speed_active;
            allowed = true;
        } else {
            reason = "Coaster needs to be reset";
        }
    }
    if (speed_view != nullptr) {
        speed_view->set_enabled(speed_enabled);
        if (speed_view != nullptr) {
            speed_view->set_integer_value(static_cast<std::int32_t>(train->target_speed));
        }
    }
    lamp_button.button.enable(allowed, reason);
    lamp_button.button.set_blinking(allowed);
    lamp_button.set_lit(train->target_speed_active);
    lamp_button.update(time);
}

void TrainSpeedRideControl::button_pressed(std::int32_t button) {
    if (button != 0) {
        return;
    }
    train->control(train->target_speed_active ? TrainControl::release_target_speed : TrainControl::control_target_speed, 0.0);
    lamp_button.button.flash_pressed();
}

void TrainSpeedRideControl::value_changed(std::int32_t button, double value) {
    if (button != 1) {
        return;
    }
    train->control(TrainControl::set_target_speed, value);
}

TrainSpeedRideControl::TrainSpeedRideControl(char const* new_label, NLTrain* new_train) : TrainRideControl(new_train), label(new_label) {
    sanitize_ride_control_label(label);
}

TrainSpeedRideControl::~TrainSpeedRideControl() = default;
}
