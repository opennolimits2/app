#pragma once

#include <cstdint>

namespace nolimits {
enum class EnvironmentMode {
    none = 0,
    ambient = 1,
    reverberant = 2,
    zoned = 3,
    dry = 4,
    unprocessed = 5,
};
}
