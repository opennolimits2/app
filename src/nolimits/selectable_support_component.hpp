#pragma once

#include "nolimits/support.hpp"

#include <cstdint>
#include <map>

namespace nolimits {
struct SelectableSupportComponent {
    virtual Support const* as_support() const = 0;
    virtual ~SelectableSupportComponent() = 0;

    bool selected = false;
};
}
