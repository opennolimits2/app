#include "nolimits/station_platform_ride_control.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/ride_control.hpp"

namespace nolimits {
StationPlatformRideControl::StationPlatformRideControl(StationStateMachine const* new_station)
    : RideControl(RideControlCategory::station), station(new_station) {}

StationPlatformRideControl::~StationPlatformRideControl() = default;
}
