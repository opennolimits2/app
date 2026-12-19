#include "engine/lightwave/surface_block_lwo2.hpp"

#include <cstring>

namespace engine::lightwave {
bool SurfaceBlock_LWO2::ordinal_precedes(SurfaceBlock_LWO2 const& other) const {
    return std::strcmp(ordinal.c_str(), other.ordinal.c_str()) < 0;
}
}
