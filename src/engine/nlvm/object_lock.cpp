#include "engine/nlvm/object_lock.hpp"

#include "engine/nlvm/native_field_resolution.hpp"
#include "engine/nlvm/virtual_machine.hpp"

#include <cstdint>

namespace engine::nlvm {
ObjectLock::~ObjectLock() {
    if (virtual_machine != nullptr) {
        virtual_machine->unlock_objects();
    }
}

ObjectLock::ObjectLock(std::uint32_t* locked_words, VirtualMachine* machine) : words(locked_words), virtual_machine(machine) {
    ++machine->object_lock_count;
}
}
