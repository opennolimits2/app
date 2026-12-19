#pragma once

#include "engine/matrix.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstdint>

namespace engine::nlvm::native::nlvm_::math3d {
struct Matrix4x4fFields {
    NativeField elements;
    VMClass* owner_class = nullptr;
    RuntimeMethod const* constructor = nullptr;

    void set_matrix(VMState* state, std::uint32_t handle, Matrix4x3rm<double> const& matrix) const;
    ProtectedReference create(VMState* state) const;
    void resolve(VirtualMachine* machine);
};
}
