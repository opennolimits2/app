#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/nlvm/native_object_initialization.hpp"
#include "nolimits/external_ride_camera.hpp"
#include "nolimits/main.hpp"
#include "nolimits/play.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>

namespace nolimits::nativemethods::com::nolimitscoaster {
ExternalRideCamera* ExternalRideView::resolve_camera(VMState* state, std::uint32_t handle) const {
    auto const camera_entity = state->native_get_int_field(handle, &entity);
    return static_cast<ExternalRideCamera*>(
        resolve_native_object(state, static_cast<std::uint32_t>(camera_entity), external_ride_camera_interface_identifier()));
}
}

namespace nolimits {
namespace {
using namespace engine::nlvm;

using namespace nolimits::nativemethods::com::nolimitscoaster;
}

nativemethods::com::nolimitscoaster::ExternalRideView::ExternalRideView() {
    entity.initialize();
    initialize_native_fields(matrix_fields);
    initialize_native_fields(vector3f_fields);
}
}
