#include "nolimits/path_game_object_query_message.hpp"

#include "engine/game_object_message.hpp"

namespace nolimits {
PathGameObjectQueryMessage::PathGameObjectQueryMessage()
    : EntityMessageUserDefined(engine::GameObjectMessageType::user_defined, path_game_object_query_identifier()) {
}
}
