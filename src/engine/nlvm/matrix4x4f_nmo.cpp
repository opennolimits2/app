#include "engine/nlvm/matrix4x4f_nmo.hpp"

#include "engine/nlvm/matrix4x4f_fields.hpp"
#include "engine/nlvm/native_field_resolution.hpp"
#include "engine/nlvm/native_object_initialization.hpp"
#include "engine/nlvm/native_registry.hpp"
#include "engine/nlvm/nlvm_native.hpp"
#include "engine/nlvm/vector3f_fields.hpp"
#include "engine/nlvm/vector4f_fields.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/program_environment.hpp"

#include <cstdint>

namespace engine::nlvm::native::nlvm_::math3d {
void Matrix4x4f_::Matrix4x4fNMO::resolve_fields(VirtualMachine* machine) {
    fields.resolve(machine);
    vector3f_fields.resolve(machine);
    vector4f_fields.resolve(machine);
}

using Matrix4x4f_::Matrix4x4fNMO;

std::uint32_t Matrix4x4fNMO::elements_array(VMState* state, std::uint32_t handle) const {
    auto const elements = state->object_words(handle)[fields.elements.word];
    require_reference(state, elements);
    return elements;
}
}

namespace engine::nlvm {
namespace {
using native::nlvm_::math3d::Matrix4x4f_::Matrix4x4fNMO;
}

namespace native::nlvm_::math3d {
Matrix4x4f_::Matrix4x4fNMO::Matrix4x4fNMO() {
    initialize_native_fields(fields);
    initialize_native_fields(vector3f_fields);
    initialize_native_fields(vector4f_fields);
    vector4f_fields.w.initialize();
}
}
}
