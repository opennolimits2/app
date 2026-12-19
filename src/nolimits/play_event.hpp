#pragma once

#include "engine/application_callback_handler.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/play_view.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
struct PlayEvent {
    std::unique_ptr<PlayEvent> next;
    bool continue_next = false;

    virtual ~PlayEvent() = default;
    virtual bool update(float seconds) = 0;
};
}
