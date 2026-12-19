#pragma once

#include <memory>

namespace nolimits {

struct Terrain;

using TerrainOwner = std::unique_ptr<Terrain>;

}
