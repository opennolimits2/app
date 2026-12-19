#pragma once

#include "engine/nlvm/vector3f_fields.hpp"
#include "engine/nlvm/vector4f_fields.hpp"
#include "engine/nlvm/vm_state.hpp"

namespace engine::nlvm::native::nlvm_::math3d {
namespace Vector4f_ {
struct Vector4fNMO : NativeMethodObject {
    Vector4fNMO();
    void resolve_fields(VirtualMachine* machine) override;

    Vector4fFields fields;
    Vector3fFields vector3f_fields;
};
}
}
