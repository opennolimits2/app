#pragma once

#include "engine/entity_message_user_defined.hpp"

namespace nolimits {
struct TerrainTile;

struct GetTerrainTileEntityMessage : engine::EntityMessageUserDefined {
    TerrainTile* tile = nullptr;

    GetTerrainTileEntityMessage();
};
}
