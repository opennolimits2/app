#include "engine/sdl/sdl_application.hpp"
#include "engine/system.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <ctime>

namespace engine {

void System::current_local_time(std::time_t const* time, std::tm* local, float* utc_offset_hours, bool* daylight_saving) {
    auto const seconds = time != nullptr ? *time : std::time(nullptr);
    auto& lock = engine::sdl::local_time_lock();
    lock.lock();
    *local = *std::localtime(&seconds);
    lock.unlock();
    if (utc_offset_hours != nullptr) {
        SDL_DateTime local_date_time = {};
        SDL_TimeToDateTime(SDL_SECONDS_TO_NS(seconds), &local_date_time, true);
        *utc_offset_hours = static_cast<float>(static_cast<double>(local_date_time.utc_offset) / 3600.0);
    }
    if (daylight_saving != nullptr) {
        *daylight_saving = local->tm_isdst > 0;
    }
}

}
