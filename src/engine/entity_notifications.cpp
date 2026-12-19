#include "engine/entity_notifications.hpp"

#include "engine/benaphore.hpp"
#include "engine/benaphore_guard.hpp"
#include "engine/engine.hpp"
#include "engine/entity.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>
#include <vector>

namespace engine {

namespace {

std::vector<IntrusivePointer<Entity>> retain_registered_entities() {
    std::vector<IntrusivePointer<Entity>> retained;
    retained.reserve(entities_size - 1);
    BenaphoreGuard const guard{entity_id_lock()};
    for (std::size_t index = 1; index < entities_size; ++index) {
        auto const& entity = entities()[index];
        if (entity == nullptr) {
            continue;
        }
        retained.push_back(entity);
    }
    return retained;
}

}

void notify_entities_play_begin() {
    for (auto const& entity : retain_registered_entities()) {
        entity->play_begin();
    }
}

void notify_entities_play_end() {
    for (auto const& entity : retain_registered_entities()) {
        entity->play_end();
    }
}

}
