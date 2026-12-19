#include "nolimits/get_description_entity_message.hpp"

#include <cstddef>

namespace nolimits {
GetDescriptionEntityMessage::GetDescriptionEntityMessage() : EntityMessageUserDefined(engine::GameObjectMessageType::user_defined, message_identifier()) {
}

void const* GetDescriptionEntityMessage::message_identifier() {
    static std::byte identifier{};
    return &identifier;
}
}
