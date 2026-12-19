#include "engine/abstract_input.hpp"

#include "engine/controller_state.hpp"
#include "engine/fatal_exception.hpp"
#include "engine/sound_layer_impl.hpp"
#include "engine/system.hpp"
#include "engine/thread.hpp"

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>

namespace engine {
namespace {
constexpr std::uint32_t NO_CONTROLLER_SLEEP_MILLISECONDS = 50;

constexpr std::uint32_t ACTIVE_SLEEP_MILLISECONDS = 10;

constexpr std::uint16_t first_button_bit = 1;

std::int32_t scaled_vibration_level(float level) {
    auto const scaled = level * 65535.0f;
    auto const rounding = !(scaled >= 0.0f) ? -0.49999988f : 0.5f;
    return static_cast<std::int32_t>(scaled + rounding);
}
}

AbstractInput::~AbstractInput() {
    stop_polling_thread();
}

std::int32_t AbstractInput::active_controller_index() {
    state_lock.lock();
    auto const index = active_controller;
    state_lock.unlock();
    return index;
}

bool AbstractInput::read_state(std::int32_t index, ControllerState* destination) {
    if (index < 0) {
        return false;
    }
    state_lock.lock();
    if (active_controller != index) {
        state_lock.unlock();
        return false;
    }
    auto const available = state_available;
    if (available) {
        destination->axes = state.axes;
        destination->button_masks = state.button_masks;
    }
    state_consumed = true;
    state_lock.unlock();
    return available;
}

void AbstractInput::stop_polling_thread() {
    if (polling_thread == nullptr) {
        return;
    }
    std::atomic_ref{stop_requested}.store(true, std::memory_order_release);
    polling_thread->join();
    polling_thread.reset();
}

void AbstractInput::start() {
    if (polling_thread != nullptr || uses_direct_input) {
        return;
    }
    std::atomic_ref{stop_requested}.store(false, std::memory_order_release);
    polling_thread = std::make_unique<Thread>(std::bind(&AbstractInput::poll_loop, this));
    polling_thread->set_priority(ThreadPriority::normal);
    polling_thread->start();
}

void AbstractInput::poll_loop() {
    ControllerState local;
    auto const stopped = [&] { return std::atomic_ref{stop_requested}.load(std::memory_order_relaxed); };
    if (stopped()) {
        return;
    }
    std::int32_t index = -1;
    auto enabled = true;
    auto pending = false;
    std::uint32_t masks = 0;
    do {
        if (fatal_shutdown_started() != 0) {
            wait_for_sound_frame();
        }
        state_lock.lock();
        auto const published = std::atomic_ref{polling_enabled}.load(std::memory_order_acquire);
        auto const toggled = enabled != published;
        enabled = published;
        auto changed = false;
        if (enabled) {
            auto const loaded = std::atomic_ref{vibration_levels}.load(std::memory_order_acquire);
            changed = loaded != masks;
            masks = loaded;
        }
        active_controller = index;
        if (pending) {
            pending = false;
            state.axes = local.axes;
            state.button_masks = local.button_masks;
            state_available = true;
            state_consumed = false;
        } else {
            pending = state_consumed;
        }
        if (index == -1) {
            state_available = false;
        }
        state_lock.unlock();
        if (toggled) {
            set_polling_enabled(enabled);
        }
        if (changed) {
            notify_button_masks(static_cast<std::uint16_t>(masks >> 16), static_cast<std::uint16_t>(masks & 0xffff));
        }
        auto const sleep_for = [&](std::uint32_t enabled_milliseconds) {
            System::sleep(enabled ? enabled_milliseconds : 100);
        };
        if (index == -1) {
            index = poll_active_controller();
            if (index == -1) {
                pending = false;
                sleep_for(NO_CONTROLLER_SLEEP_MILLISECONDS);
                continue;
            }
        } else if (!pending) {
            sleep_for(ACTIVE_SLEEP_MILLISECONDS);
            continue;
        }
        if (!poll_state(index, &local)) {
            pending = false;
            index = -1;
            sleep_for(NO_CONTROLLER_SLEEP_MILLISECONDS);
            continue;
        }
        pending = true;
        if ((local.button_masks[0] & first_button_bit) != 0) {
            sleep_for(ACTIVE_SLEEP_MILLISECONDS);
            continue;
        }
        index = -1;
        sleep_for(NO_CONTROLLER_SLEEP_MILLISECONDS);
    } while (!stopped());
}

std::int32_t AbstractInput::poll_active_controller() {
    return -1;
}

bool AbstractInput::poll_state(std::int32_t, ControllerState* destination) {
    *destination = {};
    return false;
}

void AbstractInput::set_polling_enabled(bool) {}

void AbstractInput::notify_button_masks(std::uint16_t, std::uint16_t) {}

void AbstractInput::set_vibration(float first_motor, float second_motor) {
    std::uint32_t high = 0;
    if (!(first_motor <= 0.0f)) {
        if (first_motor >= 1.0f) {
            high = 0xffff0000u;
        } else {
            high = static_cast<std::uint32_t>(scaled_vibration_level(first_motor)) << 16;
        }
    }
    std::uint32_t low = 0;
    if (!(second_motor <= 0.0f)) {
        if (second_motor >= 1.0f) {
            low = 0xffff;
        } else {
            low = static_cast<std::uint32_t>(scaled_vibration_level(second_motor)) & 0xffff;
        }
    }
    std::atomic_ref{vibration_levels}.store(high | low, std::memory_order_release);
}
}
