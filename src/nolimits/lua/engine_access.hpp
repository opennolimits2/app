#pragma once

#include "engine/matrix4x4.hpp"
#include "nolimits/scene_object_instance_control.hpp"

#include <cstdint>

namespace nolimits {

struct ExternalRideCamera;

}

namespace nolimits::lua {

ExternalRideCamera* create_external_ride_camera();

}
