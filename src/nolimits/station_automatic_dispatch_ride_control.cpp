#include "nolimits/station_automatic_dispatch_ride_control.hpp"

#include "nolimits/base_two_state_switch_ride_control.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/ride_control.hpp"
#include "nolimits/station.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
std::int32_t StationAutomaticDispatchRideControl::control_value() {
    return station->control_state(StationControlQuery::automatic_dispatch_active);
}

bool StationAutomaticDispatchRideControl::set_control_value(std::int32_t value) {
    return const_cast<StationStateMachine*>(station)->apply_request(static_cast<StationRequest>(value));
}

StationAutomaticDispatchRideControl::StationAutomaticDispatchRideControl(char const* new_label, StationStateMachine const* new_station)
    : BaseTwoStateSwitchRideControl(RideControlCategory::station), station(new_station), label(new_label) {
    sanitize_ride_control_label(label);
}
}
