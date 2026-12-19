#include "nolimits/station_harness_ride_control.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/ride_control.hpp"

namespace nolimits {
StationHarnessRideControl::StationHarnessRideControl(StationStateMachine const* new_station)
    : RideControl(RideControlCategory::station), station(new_station) {}

StationHarnessRideControl::~StationHarnessRideControl() = default;
}
