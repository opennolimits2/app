#include "nolimits/lua/simulation_binding.hpp"
#include "engine/engine_initialization.hpp"

#include "engine/engine.hpp"
#include "engine/spin_lock.hpp"
#include "engine/time_service.hpp"
#include "nolimits/lua/external_ride_view_binding.hpp"
#include "nolimits/main.hpp"
#include "nolimits/park.hpp"
#include "nolimits/play.hpp"
#include "nolimits/weather.hpp"

#include <mutex>

namespace nolimits {

engine::SpinLock& weather_spin_lock();

}

namespace nolimits::lua {

namespace {

struct Simulation {};

float current_wind_speed(Simulation const&) {
    auto* const play = Play::instance();
    if (play == nullptr || play->park->weather == nullptr) {
        return 0;
    }
    std::lock_guard const lock(weather_spin_lock());
    return play->park->weather->current_wind_speed();
}

float current_sun_elevation(Simulation const&) {
    auto* const play = Play::instance();
    if (play == nullptr) {
        return 0;
    }
    return play->park->sun_elevation();
}

}

float current_tick_seconds() {
    auto const* const time = &engine::engine_time();
    if (time->paused) {
        return 0;
    }
    if (time->in_sub_step) {
        return time->step_duration;
    }
    return static_cast<float>(time->frame_duration * static_cast<double>(time->time_factor));
}

void bind_simulation(sol::state& state, sol::table types) {
    types.new_usertype<Simulation>("simulation", sol::no_constructor, "current_wind_speed", sol::readonly_property(&current_wind_speed),
                                   "current_sun_elevation", sol::readonly_property(&current_sun_elevation),
                                   "current_tick_seconds", sol::readonly_property([](Simulation const&) { return current_tick_seconds(); }),
                                   "current_abs_simulation_time_seconds", sol::readonly_property([](Simulation const&) { return engine::engine_time().current_time; }),
                                   "create_external_ride_view", [](Simulation const&) { return create_external_ride_view(); });
    state["simulation"] = Simulation{};
}

}
