#pragma once

#include "engine/intrusive_pointer.hpp"

#include <sol/sol.hpp>

#include <vector>

namespace nolimits {

struct ExternalRideCamera;

}

namespace nolimits::lua {

struct ExternalRideView {
    ExternalRideCamera* camera = nullptr;
};

ExternalRideView create_external_ride_view();
std::vector<engine::IntrusivePointer<ExternalRideCamera>>& created_external_ride_cameras();
void bind_external_ride_view(sol::table types);

}
