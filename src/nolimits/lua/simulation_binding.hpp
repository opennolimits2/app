#pragma once

#include <sol/sol.hpp>

namespace nolimits::lua {

float current_tick_seconds();
void bind_simulation(sol::state& state, sol::table types);

}
