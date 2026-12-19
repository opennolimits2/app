#pragma once

#include "engine/controller_state.hpp"
#include "engine/spin_lock.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace engine {
struct Thread;

struct AbstractInput {
    virtual ~AbstractInput() = 0;
    virtual std::int32_t poll_active_controller();
    virtual bool poll_state(std::int32_t index, ControllerState* destination);
    virtual void set_polling_enabled(bool enabled);
    virtual void notify_button_masks(std::uint16_t high, std::uint16_t low);

    std::unique_ptr<Thread> polling_thread;
    SpinLock state_lock;
    std::int32_t active_controller = -1;
    bool state_available = false;
    bool state_consumed = false;
    bool uses_direct_input = false;
    std::uint32_t vibration_levels = 0;
    bool polling_enabled = true;
    bool stop_requested = false;
    ControllerState state;

    void start();
    void poll_loop();
    void set_vibration(float first_motor, float second_motor);
    std::int32_t active_controller_index();
    bool read_state(std::int32_t index, ControllerState* destination);
    void stop_polling_thread();
};
}
