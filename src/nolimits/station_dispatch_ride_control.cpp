#include "nolimits/station_dispatch_ride_control.hpp"

#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/play.hpp"
#include "nolimits/ride_control.hpp"
#include "nolimits/ride_control_button.hpp"
#include "nolimits/station.hpp"

#include <cstdint>

namespace nolimits {
void StationDispatchRideControl::update(std::uint32_t time, PlayEventList**) {
    auto const enabled = station->control_state(StationControlQuery::dispatch_enabled);
    for (auto* button : {&first_button, &second_button}) {
        if (button->view != nullptr) {
            button->view->set_enabled(enabled);
        }
        button->set_blinking(enabled);
        button->update(time);
    }
}

StationDispatchRideControl::StationDispatchRideControl(StationStateMachine const* new_station)
    : RideControl(RideControlCategory::station), station(new_station) {}

StationDispatchRideControl::~StationDispatchRideControl() = default;
}
