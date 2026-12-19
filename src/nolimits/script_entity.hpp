#pragma once

#include "engine/entity.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <typeinfo>

namespace nolimits {

struct ScriptEntity : engine::Entity {
    explicit ScriptEntity(std::int32_t new_owner_entity_id) : owner_entity_id(new_owner_entity_id) {}

    std::int32_t owner_entity_id = 0;
};

ScriptEntity* create_script_entity(std::int32_t owner_entity_id);

}
