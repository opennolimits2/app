#pragma once

#include "engine/transparent_entry.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

struct RenderQueueSlot {
    std::vector<TransparentEntry> entries;
    bool in_flight = false;
};

}
