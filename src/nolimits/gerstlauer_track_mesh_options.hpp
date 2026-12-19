#pragma once

#include "engine/base_object.hpp"

#include <cfloat>
#include <cstddef>
#include <cstdint>

namespace nolimits {

struct GerstlauerTrackMeshOptions : engine::BaseObject {
    double first_extent = FLT_MAX;
    double second_extent = FLT_MAX;
    bool first_extent_set = false;
    bool second_extent_set = false;
};
}
