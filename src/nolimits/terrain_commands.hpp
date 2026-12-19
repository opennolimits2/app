#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/terrain_owner.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {

struct Park;
struct TerrainEditRecord;

struct TerrainHeightEntry {
    std::int32_t x = 0;
    std::int32_t z = 0;
    float height = 0;
};

}
