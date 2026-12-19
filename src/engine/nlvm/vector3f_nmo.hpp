#pragma once

#include "engine/nlvm/vector3f_fields.hpp"
#include "engine/nlvm/vm_state.hpp"

namespace engine::nlvm::native::nlvm_::math3d {
namespace Vector3f_ {
struct Vector3fNMO : NativeMethodObject {
    Vector3fNMO();
    void resolve_fields(VirtualMachine* machine) override;

    Vector3fFields fields;
};
}
}
