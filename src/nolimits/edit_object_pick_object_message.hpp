#pragma once

#include "engine/entity_message_user_defined.hpp"

namespace engine {
struct Entity;
}

namespace nolimits {
struct EditObjectPickObjectMessage : engine::EntityMessageUserDefined {
    engine::Entity* pick_object = nullptr;

    EditObjectPickObjectMessage();
};
}
