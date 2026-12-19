#include "engine/sdl/platform_timer.hpp"

#include "engine/sdl/sdl_native.hpp"
#include "engine/sdl/sdl_renderer_state.hpp"
#include "engine/timer.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace engine::sdl {
namespace {
struct TimerRegistry {
    std::mutex mutex;
    std::unordered_map<std::uint32_t, TimerCallback> callbacks;

    static TimerRegistry& instance();
};

TimerRegistry& TimerRegistry::instance() {
    static TimerRegistry registry;
    return registry;
}

std::uint32_t timer_tick(void* parameter, SDL_TimerID, std::uint32_t interval) {
    post_application_event(ApplicationEventSubtype::timer, nullptr, static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(parameter)));
    return interval;
}
}

void PlatformTimer::fire(std::uint32_t fired_timer_id) {
    TimerCallback fired_callback = nullptr;
    {
        auto& registry = TimerRegistry::instance();
        std::lock_guard const guard(registry.mutex);
        auto const found = registry.callbacks.find(fired_timer_id);
        if (found == registry.callbacks.end()) {
            return;
        }
        fired_callback = found->second;
    }
    fired_callback(static_cast<std::uint32_t>(SDL_GetTicks()));
}

PlatformTimer::PlatformTimer(TimerCallback callback, std::uint32_t interval_milliseconds)
    : callback(callback), interval_milliseconds(interval_milliseconds) {}

PlatformTimer::~PlatformTimer() {
    stop();
}

void PlatformTimer::start() {
    if (running) {
        return;
    }
    running = true;
    auto& state = renderer_state();
    state.lock.lock();
    std::uint32_t identifier = 1;
    auto const& identifiers = state.timer_identifiers;
    for (std::size_t index = 0; index < identifiers.size();) {
        if (identifiers[index] != identifier) {
            ++index;
            continue;
        }
        identifier = identifier == ~std::uint32_t{0} ? 1 : identifier + 1;
        index = 0;
    }
    state.timer_identifiers.push_back(identifier);
    state.lock.unlock();
    timer_id = identifier;
    {
        auto& registry = sdl::TimerRegistry::instance();
        std::lock_guard const guard(registry.mutex);
        registry.callbacks[identifier] = callback;
    }
    auto const created = SDL_AddTimer(interval_milliseconds, &sdl::timer_tick, reinterpret_cast<void*>(static_cast<std::uintptr_t>(identifier)));
    timer = reinterpret_cast<void*>(static_cast<std::uintptr_t>(created));
}

void PlatformTimer::stop() {
    if (!running) {
        return;
    }
    running = false;
    if (timer != nullptr) {
        SDL_RemoveTimer(static_cast<SDL_TimerID>(reinterpret_cast<std::uintptr_t>(timer)));
        timer = nullptr;
    }
    {
        auto& registry = sdl::TimerRegistry::instance();
        std::lock_guard const guard(registry.mutex);
        registry.callbacks.erase(timer_id);
    }
    auto& state = renderer_state();
    state.lock.lock();
    auto& identifiers = state.timer_identifiers;
    for (auto entry = identifiers.begin(); entry != identifiers.end(); ++entry) {
        if (*entry == timer_id) {
            identifiers.erase(entry);
            break;
        }
    }
    state.lock.unlock();
}
}
