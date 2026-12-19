#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/matrix4x4.hpp"
#include "engine/nlvm/native_object_initialization.hpp"
#include "engine/program_environment.hpp"
#include "engine/quaternion.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/telemetry_server.hpp"

#include <cstdint>

namespace nolimits::nativemethods::com::nolimitscoaster {
std::uint32_t Experimental::elements_array(VMState* state, std::uint32_t handle) const {
    auto const array = state->object_words(handle)[matrix_fields.elements.word];
    if (array == 0) {
        state->throw_null_pointer_exception(state->instruction_pointer);
    }
    return array;
}

engine::Matrix4x4<float> Experimental::read_matrix(VMState* state, std::uint32_t handle) const {
    return state->object_field<engine::Matrix4x4<float>>(elements_array(state, handle), engine::nlvm::array_elements_word);
}

engine::Quaternion<float> Experimental::read_quaternion(VMState* state, std::uint32_t handle) const {
    return state->object_field<engine::Quaternion<float>>(handle, vector4f_fields.x.word);
}

namespace {
using engine::nlvm::array_elements_word;
}
}

namespace nolimits {
namespace {
using namespace engine::nlvm;

using namespace nolimits::nativemethods::com::nolimitscoaster;
}

nativemethods::com::nolimitscoaster::Experimental::Experimental() {
    initialize_native_fields(matrix_fields);
    vector4f_fields.initialize();
    initialize_native_fields(vector3f_fields);
    entity.initialize();
}
}
