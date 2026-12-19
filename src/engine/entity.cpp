#include "engine/entity.hpp"

#include "engine/allege.hpp"
#include "engine/benaphore.hpp"
#include "engine/benaphore_guard.hpp"
#include "engine/engine.hpp"
#include "engine/game_object.hpp"
#include "engine/ref_object.hpp"
#include "engine/shadow_manager.hpp"

#include <algorithm>
#include <cstdint>
#include <string>

namespace engine {
void Entity::register_entity() {
    if (entity_id != 0) {
        Tools::intern_error("invalid entity id");
    }
    BenaphoreGuard const guard{entity_id_lock()};
    insert_entity(entities(), entities_size, free_entity_slots, this);
}

Entity::Entity() {
    register_entity();
}

Entity::~Entity() = default;

void Entity::release() {
    auto const id = static_cast<std::uint32_t>(entity_id);
    if (release_counting() != 1) {
        return;
    }
    unregister_entity(id);
}

bool Entity::handle_message(void*) {
    return false;
}

void Entity::play_begin() {
}

void Entity::tick(TickEntityData const*) {
}

void Entity::tick_in_parallel(TickEntityData const*) {
}

void Entity::play_end() {
}

void Entity::unregistered() {
}

bool Entity::advance_level_of_detail_fade(float) {
    return false;
}

bool Entity::name(std::string*) {
    return false;
}

void Entity::unregister_entity(std::uint32_t id) {
    if (id == 0) {
        return;
    }
    IntrusivePointer<Entity> registry_reference;
    {
        BenaphoreGuard const guard{entity_id_lock()};
        registry_reference = erase_entity(entities(), entities_size, free_entity_slots, this, id);
        if (registry_reference == nullptr) {
            return;
        }
    }
    entity_id = 0;
    unregistered();
    registry_reference.reset();
}
}
