#include "nolimits/get_terrain_tile_entity_message.hpp"

#include "nolimits/paths.hpp"
#include "nolimits/terrain.hpp"

namespace nolimits {
GetTerrainTileEntityMessage::GetTerrainTileEntityMessage() : EntityMessageUserDefined(engine::GameObjectMessageType::user_defined, terrain_tile_message_name()) {
}
}
