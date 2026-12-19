#include "nolimits/lua/engine_access.hpp"

#include "nolimits/external_ride_camera.hpp"
#include "nolimits/script_camera.hpp"

#include <new>

namespace nolimits::lua {

ExternalRideCamera* create_external_ride_camera() {
    auto* const camera = new ExternalRideCamera();
    register_script_camera(camera);
    return camera;
}

}
