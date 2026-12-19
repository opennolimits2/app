#include "nolimits/lua/special_track_binding.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/lua/simulation_mutex.hpp"
#include "nolimits/special_track.hpp"

#include <cstdint>
#include <mutex>

namespace nolimits::lua {

namespace {

std::int32_t switch_direction(SpecialTrack const& special_track) {
    std::lock_guard const lock(simulation_mutex());
    return special_track.track->state;
}

void set_switch_direction(SpecialTrack const& special_track, std::int32_t direction) {
    std::lock_guard const lock(simulation_mutex());
    auto& track = *special_track.track;
    if (special_track.coaster->operating_mode != OperatingMode::scripted || track.state == direction) {
        return;
    }
    if ((!track.state_one_selected && !track.state_zero_selected) || direction < 0 || direction >= track.state_count()) {
        return;
    }
    track.set_state(direction, false);
}

}

void bind_special_track(sol::table types) {
    types.new_usertype<SpecialTrack>("special_track", sol::no_constructor, "switch_direction", sol::property(&switch_direction, &set_switch_direction));
}

}
