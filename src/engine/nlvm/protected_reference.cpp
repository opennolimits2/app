#include "engine/nlvm/protected_reference.hpp"

#include "engine/nlvm/virtual_machine.hpp"

namespace engine::nlvm {
ProtectedReference::ProtectedReference(ProtectedReference const& other) : handle(other.handle), virtual_machine(other.virtual_machine) {
    if (handle != 0) {
        virtual_machine->protect_ref(handle);
    }
}

ProtectedReference::ProtectedReference(ProtectedReference&& other) noexcept : handle(other.handle), virtual_machine(other.virtual_machine) {
    other.handle = 0;
    other.virtual_machine = nullptr;
}

ProtectedReference& ProtectedReference::operator=(ProtectedReference const& other) {
    return *assign(other);
}

ProtectedReference& ProtectedReference::operator=(ProtectedReference&& other) {
    auto const moved_handle = other.handle;
    other.handle = 0;
    auto* const moved_machine = other.virtual_machine;
    other.virtual_machine = nullptr;
    if (handle != 0) {
        virtual_machine->unprotect_ref(handle);
    }
    handle = moved_handle;
    virtual_machine = moved_machine;
    return *this;
}

ProtectedReference::~ProtectedReference() {
    if (handle != 0) {
        virtual_machine->unprotect_ref(handle);
    }
}

ProtectedReference* ProtectedReference::assign(ProtectedReference const& other) {
    if (this == &other) {
        return this;
    }
    if (other.handle != 0) {
        other.virtual_machine->protect_ref(other.handle);
    }
    if (handle != 0) {
        virtual_machine->unprotect_ref(handle);
    }
    handle = other.handle;
    virtual_machine = other.virtual_machine;
    return this;
}

void ProtectedReference::release() {
    if (handle == 0) {
        return;
    }
    virtual_machine->unprotect_ref(handle);
    virtual_machine = nullptr;
    handle = 0;
}
}
