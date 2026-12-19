#pragma once

#include "engine/matrix.hpp"
#include "engine/stereo_view_setup.hpp"
#include "engine/vector.hpp"

#include <cstdint>
#include <optional>

namespace nolimits {

void stop_wind_sound();
void update_wind_sound(float speed);

}
