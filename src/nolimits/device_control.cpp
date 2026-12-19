#include "nolimits/device_control.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/ride_control.hpp"

#include <string>

namespace nolimits {
DeviceControl::DeviceControl(std::string const& new_name, NLCoaster* new_coaster)
    : RideControl(RideControlCategory::device), coaster(engine::IntrusivePointer<NLCoaster>::retained(new_coaster)), name(new_name) {
    sanitize_ride_control_label(name);
}

DeviceControl::~DeviceControl() = default;
}
