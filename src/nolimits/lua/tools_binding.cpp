#include "nolimits/lua/tools_binding.hpp"

#include "nolimits/motion_profile.hpp"

#include <cmath>

namespace nolimits::lua {

namespace {

template <auto profile>
double switch_ramp(double duration, double distance, double ramp_time, double time) {
    auto const position = profile(duration, distance, ramp_time, time);
    if (std::isnan(position)) {
        throw sol::error("invalid arguments");
    }
    return position;
}

}

void bind_tools(sol::state& state) {
    auto tools = state.create_named_table("tools");
    tools["switch_ramp_c1"] = &switch_ramp<&acceleration_limited_position>;
    tools["switch_ramp_c2"] = &switch_ramp<&jerk_limited_position>;
}

}
