#include "nolimits/path_game_object.hpp"

#include "engine/game_object_message.hpp"
#include "nolimits/path_game_object_query_message.hpp"

#include <cstddef>

namespace nolimits {

void const* path_game_object_query_identifier() {
    static std::byte identifier{};
    return &identifier;
}

bool PathGameObject::handle_message(void* raw_message) {
    auto* const message = static_cast<engine::EntityMessage*>(raw_message);
    if (message->type == engine::GameObjectMessageType::user_defined &&
        message->identifier == path_game_object_query_identifier()) {
        static_cast<PathGameObjectQueryMessage*>(message)->object = this;
        return true;
    }
    return engine::GameObject::handle_message(raw_message);
}
}
