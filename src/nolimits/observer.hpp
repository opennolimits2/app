#pragma once

#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
struct ObservedObject;

struct Observer {
    virtual ~Observer() = default;
    virtual void notify(ObservedObject* observed, std::int32_t change) = 0;
};
}
