#pragma once

#include "engine/nlvm/vm_state.hpp"

namespace engine::nlvm::native::nlvm_::math3d {
struct Vector4fFields {
    NativeField x;
    NativeField y;
    NativeField z;
    NativeField w;
    VMClass* owner_class = nullptr;
    RuntimeMethod const* constructor = nullptr;

    void initialize();
    void resolve(VirtualMachine* machine);
};
}
