#pragma once

#include "engine/application_callback_handler.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/play_view.hpp"

#include <cstdint>

namespace nolimits {
struct IntAsRefObject : engine::RefObject {
    explicit IntAsRefObject(std::int32_t integer) : value(integer) {}

    std::int32_t value = 0;
};
}
