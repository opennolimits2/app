#pragma once

#include "engine/nlvm/virtual_machine.hpp"
#include "engine/nlvm/vm_class.hpp"

#include <cstdint>

namespace engine::nlvm {
struct VirtualMachine;

struct ProtectedReference {
    std::uint32_t handle = 0;
    VirtualMachine* virtual_machine = nullptr;

    ProtectedReference() = default;
    ProtectedReference(ProtectedReference const& other);
    ProtectedReference(ProtectedReference&& other) noexcept;
    ProtectedReference& operator=(ProtectedReference const& other);
    ProtectedReference& operator=(ProtectedReference&& other);
    ~ProtectedReference();

    ProtectedReference* assign(ProtectedReference const& other);
    void release();
};
}
