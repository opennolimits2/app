#include "nolimits/station_flyer_car_ride_control.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/ride_control.hpp"

namespace nolimits {
StationFlyerCarRideControl::StationFlyerCarRideControl(StationStateMachine const* new_station)
    : RideControl(RideControlCategory::station), station(new_station) {}

StationFlyerCarRideControl::~StationFlyerCarRideControl() = default;
}
