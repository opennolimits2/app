#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace engine {

struct EntityExtraDataSlot {
    std::uint32_t index = 0;
};

struct EntityExtraDataSlotLock {
    std::int32_t index = -1;

    EntityExtraDataSlotLock() = default;
    explicit EntityExtraDataSlotLock(std::int32_t locked_index) : index(locked_index) {}
    EntityExtraDataSlotLock(EntityExtraDataSlotLock const&) = delete;
    EntityExtraDataSlotLock& operator=(EntityExtraDataSlotLock const&) = delete;
    ~EntityExtraDataSlotLock();
};

EntityExtraDataSlotLock lock_entity_extra_data_slot(std::uint32_t index);
void unlock_entity_extra_data_slot(std::int32_t* slot);

inline EntityExtraDataSlotLock::~EntityExtraDataSlotLock() {
    if (index >= 0) {
        unlock_entity_extra_data_slot(&index);
    }
}

std::array<std::vector<std::uint32_t>, 8>& entity_extra_data_slots();
std::uint32_t* entity_extra_data(EntityExtraDataSlot const* slot, std::uint32_t entity_id);
std::int32_t allocate_entity_extra_data_slot();
void release_entity_extra_data_slot(std::uint32_t index);

}
