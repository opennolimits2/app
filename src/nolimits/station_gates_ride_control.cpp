#include "nolimits/station_gates_ride_control.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/ride_control.hpp"

namespace nolimits {
StationGatesRideControl::StationGatesRideControl(StationStateMachine const* new_station)
    : RideControl(RideControlCategory::station), station(new_station) {}

StationGatesRideControl::~StationGatesRideControl() = default;
}
