#pragma once

#include "engine/nlvm/vm_class.hpp"

#include <cstdint>

namespace engine::nlvm {
struct VirtualMachine;

struct ObjectLock {
    std::uint32_t* words = nullptr;
    VirtualMachine* virtual_machine = nullptr;

    ObjectLock() = default;
    ObjectLock(std::uint32_t* locked_words, VirtualMachine* machine);
    ObjectLock(ObjectLock const&) = delete;
    ObjectLock& operator=(ObjectLock const&) = delete;
    ~ObjectLock();
};
}
