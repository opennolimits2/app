#pragma once

#include <cstdint>
#include <map>

namespace nolimits {
struct ColorableSupportComponent {
    virtual ~ColorableSupportComponent();

    std::int32_t color_index = -1;
};
}
