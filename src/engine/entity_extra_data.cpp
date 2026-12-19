#include "engine/entity_extra_data.hpp"

#include "engine/engine.hpp"
#include "engine/mutex.hpp"
#include "engine/render_view.hpp"
#include "engine/runtime_exception.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

namespace {

constexpr std::uint32_t UNSET_ENTITY_EXTRA_DATA = 0xfffffffe;

}

std::uint32_t* entity_extra_data(EntityExtraDataSlot const* slot, std::uint32_t entity_id) {
    auto& slots = entity_extra_data_slots();
    if (slot->index >= slots.size()) {
        throw_runtime_exception("invalid entity extra data slot");
    }
    auto& values = slots[slot->index];
    if (values.size() <= entity_id) {
        values.resize(static_cast<std::size_t>(entity_id) + 1, UNSET_ENTITY_EXTRA_DATA);
    }
    return values.data() + entity_id;
}

EntityExtraDataSlotLock lock_entity_extra_data_slot(std::uint32_t index) {
    auto& mutexes = entity_extra_data_mutexes();
    if (index >= mutexes.size()) {
        throw_runtime_exception("invalid entity extra data slot index");
    }
    mutexes[index].lock();
    return EntityExtraDataSlotLock(static_cast<std::int32_t>(index));
}

void unlock_entity_extra_data_slot(std::int32_t* slot) {
    auto& mutexes = entity_extra_data_mutexes();
    auto const index = static_cast<std::uint32_t>(*slot);
    if (index >= mutexes.size()) {
        throw_runtime_exception("invalid entity extra data slot token");
    }
    mutexes[index].unlock();
    *slot = -1;
}

std::int32_t allocate_entity_extra_data_slot() {
    auto& slots = entity_extra_data_slots();
    auto& mutexes = entity_extra_data_mutexes();
    for (std::size_t index = 0; index < slots.size(); ++index) {
        mutexes[index].lock();
        if (slots[index].empty()) {
            slots[index].reserve(entities_size);
            slots[index].resize(1, UNSET_ENTITY_EXTRA_DATA);
            mutexes[index].unlock();
            return static_cast<std::int32_t>(index);
        }
        mutexes[index].unlock();
    }
    throw_runtime_exception("too many entity extra data slots");
}

void release_entity_extra_data_slot(std::uint32_t index) {
    auto& slots = entity_extra_data_slots();
    if (index >= slots.size()) {
        throw_runtime_exception("invalid entity extra data slot");
    }
    auto& mutex = entity_extra_data_mutexes()[index];
    mutex.lock();
    slots[index].clear();
    mutex.unlock();
}

std::array<std::vector<std::uint32_t>, 8>& entity_extra_data_slots() {
    static std::array<std::vector<std::uint32_t>, 8> slots;
    return slots;
}

}
