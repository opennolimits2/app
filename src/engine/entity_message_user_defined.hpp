#pragma once

#include "engine/entity_message.hpp"

namespace engine {
struct EntityMessageUserDefined : EntityMessage {
    using EntityMessage::EntityMessage;
};
}
