#pragma once

#include "engine/entity_message_user_defined.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
struct GetDescriptionEntityMessage : engine::EntityMessageUserDefined {
    std::string description;
    std::int32_t sender_entity_id = 0;

    GetDescriptionEntityMessage();
    static void const* message_identifier();
};
}
