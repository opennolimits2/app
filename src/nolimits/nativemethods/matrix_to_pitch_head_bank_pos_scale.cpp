#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/color.hpp"
#include "engine/nlvm/native_field_resolution.hpp"
#include "engine/nlvm/native_object_initialization.hpp"

#include <cstdint>

namespace nolimits::nativemethods::com::nolimitscoaster {
using engine::nlvm::VirtualMachine;

void Tools_::MatrixToPitchHeadBankPosScale::resolve_fields(VirtualMachine* machine) {
    vector3f_fields.resolve(machine);
    matrix_fields.resolve(machine);
}
}

namespace nolimits {
namespace {
using namespace engine::nlvm;

using namespace nolimits::nativemethods::com::nolimitscoaster;
}

nativemethods::com::nolimitscoaster::Tools_::MatrixToPitchHeadBankPosScale::MatrixToPitchHeadBankPosScale() {
    initialize_native_fields(vector3f_fields);
    initialize_native_fields(matrix_fields);
}
}

namespace nolimits::nativemethods::com::nolimitscoaster {
namespace {
using engine::nlvm::array_elements_word;
}

void Tools_::MatrixToPitchHeadBankPosScale::run(VMState* state) {
    auto const scale_handle = state->native_pop_reference();
    auto const translation_handle = state->native_pop_reference();
    auto const rotation_handle = state->native_pop_reference();
    auto const matrix_handle = state->native_pop_reference();
    auto const elements = state->checked_object_words(matrix_handle)[matrix_fields.elements.word];
    auto const matrix = engine::nlvm::load_value<engine::Matrix4x4<float>>(state->checked_object_words(elements) + array_elements_word);
    engine::Vector3<float> rotation;
    engine::Vector3<float> translation;
    engine::Vector3<float> scale;
    decompose_scene_object_matrix4x4(matrix, rotation, translation, scale);
    set_vector3(state, rotation_handle, rotation);
    set_vector3(state, translation_handle, translation);
    set_vector3(state, scale_handle, scale);
}

void Tools_::MatrixToPitchHeadBankPosScale::set_vector3(VMState* state, std::uint32_t handle, engine::Vector3<float> const& value) const {
    if (handle == 0) {
        return;
    }
    state->native_set_float_fields(handle, 3, &vector3f_fields.x, &value.x);
}
}
