#include "engine/owned_entity_extra_data_slot.hpp"

#include "engine/allege.hpp"
#include "engine/entity_extra_data.hpp"
#include "engine/mutex.hpp"

#include <cstdint>

namespace engine {
OwnedEntityExtraDataSlot::~OwnedEntityExtraDataSlot() {
    reset();
}

void OwnedEntityExtraDataSlot::allocate() {
    if (index != -1) {
        return;
    }
    index = allocate_entity_extra_data_slot();
    ASSERT(index != -1);
}

void OwnedEntityExtraDataSlot::reset() {
    if (index == -1) {
        return;
    }
    release_entity_extra_data_slot(static_cast<std::uint32_t>(index));
    index = -1;
}
}
