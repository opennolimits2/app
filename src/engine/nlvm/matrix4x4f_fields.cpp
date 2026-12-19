#include "engine/nlvm/matrix4x4f_fields.hpp"

#include "engine/linear_algebra.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/program_environment.hpp"

#include <cstdint>

namespace engine::nlvm::native::nlvm_::math3d {
ProtectedReference Matrix4x4fFields::create(VMState* state) const {
    return state->native_construct_object(owner_class, constructor);
}

void Matrix4x4fFields::set_matrix(VMState* state, std::uint32_t handle, Matrix4x3rm<double> const& matrix) const {
    auto const array = state->checked_object_words(handle)[elements.word];
    Matrix4x4<float> converted;
    convert_to_matrix4x4(matrix, converted);
    state->set_object_field(array, array_elements_word, converted);
}
}
