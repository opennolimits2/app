#include "engine/nlvm/vector3f_nmo.hpp"

#include "engine/nlvm/native_field_resolution.hpp"
#include "engine/nlvm/native_object_initialization.hpp"
#include "engine/nlvm/nlvm_native.hpp"
#include "engine/nlvm/vector3f_fields.hpp"

namespace engine::nlvm::native::nlvm_::math3d {
void Vector3f_::Vector3fNMO::resolve_fields(VirtualMachine* machine) {
    fields.resolve(machine);
}
}

namespace engine::nlvm {
namespace {
using native::nlvm_::math3d::Vector3f_::Vector3fNMO;
}

namespace native::nlvm_::math3d {
Vector3f_::Vector3fNMO::Vector3fNMO() {
    initialize_native_fields(fields);
}
}
}
