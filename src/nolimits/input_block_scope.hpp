#pragma once

#include "nolimits/editor.hpp"

namespace nolimits {
struct InputBlockScope {
    InputBlockScope() {
        enter_input_block();
    }

    ~InputBlockScope() {
        leave_input_block();
    }

    InputBlockScope(InputBlockScope const&) = delete;
    InputBlockScope& operator=(InputBlockScope const&) = delete;
};
}
