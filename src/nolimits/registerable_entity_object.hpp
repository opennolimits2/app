#pragma once

#include "engine/entity.hpp"
#include "engine/nlvm/virtual_machine.hpp"

#include <cstdint>

namespace nolimits {
struct RegisterableEntityObject : engine::Entity {
    bool registered = false;

    void const* query_interface(void const* identifier) const override;
    void unregistered() override;
    void unregister_registered_entity();
};
}
