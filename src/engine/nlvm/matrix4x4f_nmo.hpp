#pragma once

#include "engine/nlvm/matrix4x4f_fields.hpp"
#include "engine/nlvm/vector3f_fields.hpp"
#include "engine/nlvm/vector4f_fields.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstdint>

namespace engine::nlvm::native::nlvm_::math3d {
namespace Matrix4x4f_ {
struct Matrix4x4fNMO : NativeMethodObject {
    Matrix4x4fNMO();
    void resolve_fields(VirtualMachine* machine) override;
    std::uint32_t elements_array(VMState* state, std::uint32_t handle) const;

    Matrix4x4fFields fields;
    Vector3fFields vector3f_fields;
    Vector4fFields vector4f_fields;
};
}
}
