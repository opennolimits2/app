#include "engine/nlvm/vector3f_fields.hpp"

#include "engine/nlvm/vm_state.hpp"

namespace engine::nlvm::native::nlvm_::math3d {
ProtectedReference Vector3fFields::create_constructed(VMState* state) const {
    return state->native_construct_object(owner_class, constructor);
}

ProtectedReference Vector3fFields::create(VMState* state) const {
    return state->native_create_object(owner_class);
}
}
