#pragma once

#include "engine/nlvm/vm_state.hpp"

namespace engine::nlvm::native::nlvm_::math3d {
struct Vector3fFields {
    NativeField x;
    NativeField y;
    NativeField z;
    VMClass* owner_class = nullptr;
    RuntimeMethod const* constructor = nullptr;

    ProtectedReference create(VMState* state) const;
    ProtectedReference create_constructed(VMState* state) const;
    void resolve(VirtualMachine* machine);
};
}
