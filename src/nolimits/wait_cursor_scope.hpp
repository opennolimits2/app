#pragma once

#include "nolimits/main_intern.hpp"

namespace nolimits {

struct WaitCursorScope {
    bool active;

    explicit WaitCursorScope(bool enabled) : active(enabled) {
        if (active) {
            engine::gui::SystemCursor::push_wait();
        }
    }

    ~WaitCursorScope() {
        if (active) {
            engine::gui::SystemCursor::pop_wait();
        }
    }

    WaitCursorScope(WaitCursorScope const&) = delete;
    WaitCursorScope& operator=(WaitCursorScope const&) = delete;
};

}
