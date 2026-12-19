#include "nolimits/registerable_entity_object.hpp"

#include "engine/entity.hpp"
#include "nolimits/various_types.hpp"

namespace nolimits {
void const* RegisterableEntityObject::query_interface(void const* identifier) const {
    if (identifier == registerable_entity_object_interface_identifier()) {
        return this;
    }
    return engine::BaseObject::query_interface(identifier);
}

void RegisterableEntityObject::unregistered() {
    if (registered) {
        unregister_registered_entity();
    }
}
}
