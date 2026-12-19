#include "engine/nlvm/vector4f_nmo.hpp"

#include "engine/nlvm/native_field_resolution.hpp"
#include "engine/nlvm/native_object_initialization.hpp"
#include "engine/nlvm/native_registry.hpp"
#include "engine/nlvm/nlvm_native.hpp"
#include "engine/nlvm/vector3f_fields.hpp"
#include "engine/nlvm/vector4f_fields.hpp"

namespace engine::nlvm::native::nlvm_::math3d {
void Vector4f_::Vector4fNMO::resolve_fields(VirtualMachine* machine) {
    fields.resolve(machine);
    vector3f_fields.resolve(machine);
}
}

namespace engine::nlvm {
namespace {
using native::nlvm_::math3d::Vector4f_::Vector4fNMO;
}

namespace native::nlvm_::math3d {
Vector4f_::Vector4fNMO::Vector4fNMO() {
    initialize_native_fields(fields);
    fields.w.initialize();
    initialize_native_fields(vector3f_fields);
}
}
}
