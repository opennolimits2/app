#include "engine/nlvm/matrix4x4f_nmo.hpp"

#include "engine/linear_algebra.hpp"
#include "engine/nlvm/nlvm_native_math3d.hpp"
#include "engine/nlvm/vector3f_fields.hpp"
#include "engine/nlvm/vector3f_nmo.hpp"
#include "engine/nlvm/vector4f_fields.hpp"
#include "engine/nlvm/vector4f_nmo.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/program_environment.hpp"

#include <cmath>
#include <cstdint>

namespace engine::nlvm::native::nlvm_::math3d {
using Matrix4x4f_::Matrix4x4fNMO;
using Vector3f_::Vector3fNMO;
using Vector4f_::Vector4fNMO;

namespace {

void require_argument(VMState* state, std::uint32_t handle, char const* message) {
    if (handle == 0) {
        NativeContext const context{.state = state};
        throw_illegal_argument_exception(&context, message);
    }
}

Matrix4x4<float> matrix_at(VMState const* state, std::uint32_t elements) {
    return state->object_field<Matrix4x4<float>>(elements, array_elements_word);
}

void set_matrix_at(VMState const* state, std::uint32_t elements, Matrix4x4<float> const& matrix) {
    state->set_object_field(elements, array_elements_word, matrix);
}
}

void vector3f_set_zero(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    state->set_object_field(state->native_pop_reference(), native.fields.x.word, Vector3<float>{.x = 0, .y = 0, .z = 0});
    state->native_method = nullptr;
}

void vector3f_set_vector(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const other = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    require_reference(state, other);
    auto const source = state->object_field<Vector3<float>>(other, native.fields.x.word);
    state->set_object_field(self, native.fields.x.word, source);
    state->native_method = nullptr;
}

void vector3f_set_scalar(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const value = state->native_pop_float();
    state->set_object_field(state->native_pop_reference(), native.fields.x.word, Vector3<float>{.x = value, .y = value, .z = value});
    state->native_method = nullptr;
}

void vector3f_set_components(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const z = state->native_pop_float();
    auto const y = state->native_pop_float();
    auto const x = state->native_pop_float();
    state->set_object_field(state->native_pop_reference(), native.fields.x.word, Vector3<float>{.x = x, .y = y, .z = z});
    state->native_method = nullptr;
}

void vector3f_add_vector(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const other = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    require_reference(state, other);
    auto const target = state->object_field<Vector3<float>>(self, native.fields.x.word);
    auto const source = state->object_field<Vector3<float>>(other, native.fields.x.word);
    state->set_object_field(self, native.fields.x.word,
                            Vector3<float>{.x = source.x + target.x, .y = source.y + target.y, .z = source.z + target.z});
    state->native_method = nullptr;
}

void vector3f_add_scalar(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const value = state->native_pop_float();
    auto const self = state->native_pop_reference();
    auto const target = state->object_field<Vector3<float>>(self, native.fields.x.word);
    state->set_object_field(self, native.fields.x.word, Vector3<float>{.x = value + target.x, .y = value + target.y, .z = value + target.z});
    state->native_method = nullptr;
}

void vector3f_sub_vector(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const other = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    require_reference(state, other);
    auto const target = state->object_field<Vector3<float>>(self, native.fields.x.word);
    auto const source = state->object_field<Vector3<float>>(other, native.fields.x.word);
    state->set_object_field(self, native.fields.x.word,
                            Vector3<float>{.x = target.x - source.x, .y = target.y - source.y, .z = target.z - source.z});
    state->native_method = nullptr;
}

void vector3f_sub_scalar(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const value = state->native_pop_float();
    auto const self = state->native_pop_reference();
    auto const target = state->object_field<Vector3<float>>(self, native.fields.x.word);
    state->set_object_field(self, native.fields.x.word, Vector3<float>{.x = target.x - value, .y = target.y - value, .z = target.z - value});
    state->native_method = nullptr;
}

void vector3f_mul_vector(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const other = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    require_argument(state, other, "vec is null");
    auto const target = state->object_field<Vector3<float>>(self, native.fields.x.word);
    auto const source = state->object_field<Vector3<float>>(other, native.fields.x.word);
    state->set_object_field(self, native.fields.x.word,
                            Vector3<float>{.x = source.x * target.x, .y = source.y * target.y, .z = source.z * target.z});
    state->native_method = nullptr;
}

void vector3f_mul_scalar(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const value = state->native_pop_float();
    auto const self = state->native_pop_reference();
    auto const target = state->object_field<Vector3<float>>(self, native.fields.x.word);
    state->set_object_field(self, native.fields.x.word, Vector3<float>{.x = target.x * value, .y = target.y * value, .z = value * target.z});
    state->native_method = nullptr;
}

void vector3f_div_vector(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const other = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    require_argument(state, other, "vec is null");
    auto const target = state->object_field<Vector3<float>>(self, native.fields.x.word);
    auto const source = state->object_field<Vector3<float>>(other, native.fields.x.word);
    state->set_object_field(self, native.fields.x.word,
                            Vector3<float>{.x = target.x / source.x, .y = target.y / source.y, .z = target.z / source.z});
    state->native_method = nullptr;
}

void vector3f_div_scalar(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const value = state->native_pop_float();
    auto const self = state->native_pop_reference();
    auto const target = state->object_field<Vector3<float>>(self, native.fields.x.word);
    state->set_object_field(self, native.fields.x.word, Vector3<float>{.x = target.x / value, .y = target.y / value, .z = target.z / value});
    state->native_method = nullptr;
}

void vector3f_normalize(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const self = state->native_pop_reference();
    auto const target = state->object_field<Vector3<float>>(self, native.fields.x.word);
    auto const x = target.x;
    auto const y = target.y;
    auto const z = target.z;
    auto const length = std::sqrt(x * x + y * y + z * z);
    if (length == 0) {
        state->set_object_field(self, native.fields.x.word, Vector3<float>{.x = 0, .y = 0, .z = 0});
    } else {
        state->set_object_field(self, native.fields.x.word, Vector3<float>{.x = x / length, .y = y / length, .z = z / length});
    }
    state->native_push_float(length);
    state->native_method = nullptr;
}

void vector3f_cross(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const second = state->native_pop_reference();
    auto const first = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    require_reference(state, first);
    require_reference(state, second);
    Vector3<float> result;
    cross_dispatched(state->object_field<Vector3<float>>(first, native.fields.x.word), state->object_field<Vector3<float>>(second, native.fields.x.word),
                     result);
    state->set_object_field(self, native.fields.x.word, result);
    state->native_method = nullptr;
}

void vector3f_dot(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const other = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    require_reference(state, other);
    auto const left = state->object_field<Vector3<float>>(self, native.fields.x.word);
    auto const right = state->object_field<Vector3<float>>(other, native.fields.x.word);
    state->native_push_float(left.x * right.x + left.y * right.y + left.z * right.z);
    state->native_method = nullptr;
}

void vector3f_length(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const source = state->object_field<Vector3<float>>(state->native_pop_reference(), native.fields.x.word);
    state->native_push_float(std::sqrt(source.x * source.x + source.y * source.y + source.z * source.z));
    state->native_method = nullptr;
}

void vector3f_sqr_length(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const source = state->object_field<Vector3<float>>(state->native_pop_reference(), native.fields.x.word);
    state->native_push_float(source.x * source.x + source.y * source.y + source.z * source.z);
    state->native_method = nullptr;
}

void vector3f_distance(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const other = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    require_argument(state, other, "vec is null");
    auto const left = state->object_field<Vector3<float>>(self, native.fields.x.word);
    auto const right = state->object_field<Vector3<float>>(other, native.fields.x.word);
    auto const x = left.x - right.x;
    auto const y = left.y - right.y;
    auto const z = left.z - right.z;
    state->native_push_float(std::sqrt(x * x + y * y + z * z));
    state->native_method = nullptr;
}

void vector3f_sqr_distance(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const other = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    require_argument(state, other, "vec is null");
    auto const left = state->object_field<Vector3<float>>(self, native.fields.x.word);
    auto const right = state->object_field<Vector3<float>>(other, native.fields.x.word);
    auto const x = left.x - right.x;
    auto const y = left.y - right.y;
    auto const z = left.z - right.z;
    state->native_push_float(x * x + y * y + z * z);
    state->native_method = nullptr;
}

void vector3f_lerp(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector3fNMO>();
    auto const second = state->native_pop_reference();
    auto const first = state->native_pop_reference();
    auto const factor = state->native_pop_float();
    auto const self = state->native_pop_reference();
    require_argument(state, first, "a is null");
    require_argument(state, second, "b is null");
    auto const from = state->object_field<Vector3<float>>(first, native.fields.x.word);
    auto const to = state->object_field<Vector3<float>>(second, native.fields.x.word);
    auto const weight = 1.0f - factor;
    auto const from_z = weight * from.z;
    auto const to_z = factor * to.z;
    auto const z = from_z + to_z;
    auto const from_x = from.x * weight;
    auto const from_y = from.y * weight;
    auto const to_x = to.x * factor;
    auto const to_y = to.y * factor;
    auto const x = from_x + to_x;
    auto const y = from_y + to_y;
    state->set_object_field(self, native.fields.x.word, Vector3<float>{.x = x, .y = y, .z = z});
    state->native_method = nullptr;
}

void vector4f_set_zero(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector4fNMO>();
    state->set_object_field(state->native_pop_reference(), native.fields.x.word, Vector4<float>{.x = 0, .y = 0, .z = 0, .w = 0});
    state->native_method = nullptr;
}

void vector4f_set_vector(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector4fNMO>();
    auto const other = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    require_argument(state, other, "vec is null");
    auto const source = state->object_field<Vector4<float>>(other, native.fields.x.word);
    state->set_object_field(self, native.fields.x.word, source);
    state->native_method = nullptr;
}

void vector4f_set_vector3f_and_w(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector4fNMO>();
    auto const w = state->native_pop_float();
    auto const other = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    require_argument(state, other, "vec is null");
    auto const source = state->object_field<Vector3<float>>(other, native.vector3f_fields.x.word);
    state->set_object_field(self, native.fields.x.word, Vector4<float>{.x = source.x, .y = source.y, .z = source.z, .w = w});
    state->native_method = nullptr;
}

void vector4f_set_scalar(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector4fNMO>();
    auto const value = state->native_pop_float();
    state->set_object_field(state->native_pop_reference(), native.fields.x.word, Vector4<float>{.x = value, .y = value, .z = value, .w = value});
    state->native_method = nullptr;
}

void vector4f_set_components(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector4fNMO>();
    auto const w = state->native_pop_float();
    auto const z = state->native_pop_float();
    auto const y = state->native_pop_float();
    auto const x = state->native_pop_float();
    state->set_object_field(state->native_pop_reference(), native.fields.x.word, Vector4<float>{.x = x, .y = y, .z = z, .w = w});
    state->native_method = nullptr;
}

void vector4f_add_vector(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector4fNMO>();
    auto const other = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    require_argument(state, other, "vec is null");
    auto const source = state->object_field<Vector4<float>>(other, native.fields.x.word);
    auto const current = state->object_field<Vector4<float>>(self, native.fields.x.word);
    state->set_object_field(self, native.fields.x.word,
                            Vector4<float>{.x = source.x + current.x, .y = source.y + current.y, .z = source.z + current.z, .w = source.w + current.w});
    state->native_method = nullptr;
}

void vector4f_add_scalar(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector4fNMO>();
    auto const value = state->native_pop_float();
    auto const self = state->native_pop_reference();
    auto const current = state->object_field<Vector4<float>>(self, native.fields.x.word);
    state->set_object_field(self, native.fields.x.word,
                            Vector4<float>{.x = value + current.x, .y = value + current.y, .z = value + current.z, .w = value + current.w});
    state->native_method = nullptr;
}

void vector4f_sub_vector(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector4fNMO>();
    auto const other = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    require_argument(state, other, "vec is null");
    auto const source = state->object_field<Vector4<float>>(other, native.fields.x.word);
    auto const current = state->object_field<Vector4<float>>(self, native.fields.x.word);
    state->set_object_field(self, native.fields.x.word,
                            Vector4<float>{.x = current.x - source.x, .y = current.y - source.y, .z = current.z - source.z, .w = current.w - source.w});
    state->native_method = nullptr;
}

void vector4f_sub_scalar(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector4fNMO>();
    auto const value = state->native_pop_float();
    auto const self = state->native_pop_reference();
    auto const current = state->object_field<Vector4<float>>(self, native.fields.x.word);
    state->set_object_field(self, native.fields.x.word,
                            Vector4<float>{.x = current.x - value, .y = current.y - value, .z = current.z - value, .w = current.w - value});
    state->native_method = nullptr;
}

void vector4f_mul_vector(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector4fNMO>();
    auto const other = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    require_argument(state, other, "vec is null");
    auto const source = state->object_field<Vector4<float>>(other, native.fields.x.word);
    auto const current = state->object_field<Vector4<float>>(self, native.fields.x.word);
    state->set_object_field(self, native.fields.x.word,
                            Vector4<float>{.x = source.x * current.x, .y = source.y * current.y, .z = source.z * current.z, .w = source.w * current.w});
    state->native_method = nullptr;
}

void vector4f_mul_scalar(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector4fNMO>();
    auto const value = state->native_pop_float();
    auto const self = state->native_pop_reference();
    auto const current = state->object_field<Vector4<float>>(self, native.fields.x.word);
    state->set_object_field(self, native.fields.x.word,
                            Vector4<float>{.x = current.x * value, .y = current.y * value, .z = current.z * value, .w = current.w * value});
    state->native_method = nullptr;
}

void vector4f_div_vector(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector4fNMO>();
    auto const other = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    require_argument(state, other, "vec is null");
    auto const source = state->object_field<Vector4<float>>(other, native.fields.x.word);
    auto const current = state->object_field<Vector4<float>>(self, native.fields.x.word);
    state->set_object_field(self, native.fields.x.word,
                            Vector4<float>{.x = current.x / source.x, .y = current.y / source.y, .z = current.z / source.z, .w = current.w / source.w});
    state->native_method = nullptr;
}

void vector4f_div_scalar(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector4fNMO>();
    auto const value = state->native_pop_float();
    auto const self = state->native_pop_reference();
    auto const current = state->object_field<Vector4<float>>(self, native.fields.x.word);
    state->set_object_field(self, native.fields.x.word,
                            Vector4<float>{.x = current.x / value, .y = current.y / value, .z = current.z / value, .w = current.w / value});
    state->native_method = nullptr;
}

void vector4f_lerp(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector4fNMO>();
    auto const second = state->native_pop_reference();
    auto const first = state->native_pop_reference();
    auto const factor = state->native_pop_float();
    auto const self = state->native_pop_reference();
    require_argument(state, first, "a is null");
    require_argument(state, second, "b is null");
    auto const from = state->object_field<Vector4<float>>(first, native.fields.x.word);
    auto const to = state->object_field<Vector4<float>>(second, native.fields.x.word);
    auto const weight = 1.0f - factor;
    auto const weighted_from = from * weight;
    auto const weighted_to = to * factor;
    state->set_object_field(self, native.fields.x.word, weighted_from + weighted_to);
    state->native_method = nullptr;
}

void vector4f_dot(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Vector4fNMO>();
    auto const other = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    require_reference(state, other);
    auto const left = state->object_field<Vector4<float>>(self, native.fields.x.word);
    auto const right = state->object_field<Vector4<float>>(other, native.fields.x.word);
    state->native_push_float(left.x * right.x + left.y * right.y + left.z * right.z + left.w * right.w);
    state->native_method = nullptr;
}

void matrix4x4f_init_identity(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Matrix4x4fNMO>();
    set_matrix_at(state, native.elements_array(state, state->native_pop_reference()), Matrix4x4<float>::identity());
    state->native_method = nullptr;
}

void matrix4x4f_init_matrix(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Matrix4x4fNMO>();
    auto const other = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    if (other == self) {
        state->native_method = nullptr;
        return;
    }
    auto const elements = native.elements_array(state, self);
    require_reference(state, other);
    auto const other_elements = native.elements_array(state, other);
    set_matrix_at(state, elements, matrix_at(state, other_elements));
    state->native_method = nullptr;
}

void matrix4x4f_init_scale_components(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Matrix4x4fNMO>();
    auto const z = state->native_pop_float();
    auto const y = state->native_pop_float();
    auto const x = state->native_pop_float();
    set_matrix_at(state, native.elements_array(state, state->native_pop_reference()), Matrix4x4<float>::scaling(x, y, z));
    state->native_method = nullptr;
}

void matrix4x4f_init_scale_vector(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Matrix4x4fNMO>();
    auto const vector = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    auto const elements = native.elements_array(state, self);
    require_reference(state, vector);
    auto const scale = state->object_field<Vector3<float>>(vector, native.vector3f_fields.x.word);
    set_matrix_at(state, elements, Matrix4x4<float>::scaling(scale.x, scale.y, scale.z));
    state->native_method = nullptr;
}

void matrix4x4f_init_translation_components(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Matrix4x4fNMO>();
    auto const z = state->native_pop_float();
    auto const y = state->native_pop_float();
    auto const x = state->native_pop_float();
    set_matrix_at(state, native.elements_array(state, state->native_pop_reference()), Matrix4x4<float>::translation(x, y, z));
    state->native_method = nullptr;
}

void matrix4x4f_init_translation_vector(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Matrix4x4fNMO>();
    auto const vector = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    auto const elements = native.elements_array(state, self);
    require_reference(state, vector);
    auto const translation = state->object_field<Vector3<float>>(vector, native.vector3f_fields.x.word);
    set_matrix_at(state, elements, Matrix4x4<float>::translation(translation.x, translation.y, translation.z));
    state->native_method = nullptr;
}

void matrix4x4f_init_x_rotation(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Matrix4x4fNMO>();
    auto const angle = state->native_pop_float();
    auto const elements = native.elements_array(state, state->native_pop_reference());
    auto matrix = matrix_at(state, elements);
    matrix.set_rotation_around_x(angle);
    set_matrix_at(state, elements, matrix);
    state->native_method = nullptr;
}

void matrix4x4f_init_y_rotation(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Matrix4x4fNMO>();
    auto const angle = state->native_pop_float();
    auto const elements = native.elements_array(state, state->native_pop_reference());
    auto matrix = matrix_at(state, elements);
    matrix.set_rotation_around_y(angle);
    set_matrix_at(state, elements, matrix);
    state->native_method = nullptr;
}

void matrix4x4f_init_z_rotation(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Matrix4x4fNMO>();
    auto const angle = state->native_pop_float();
    auto const elements = native.elements_array(state, state->native_pop_reference());
    auto matrix = matrix_at(state, elements);
    matrix.set_rotation_around_z(angle);
    set_matrix_at(state, elements, matrix);
    state->native_method = nullptr;
}

void matrix4x4f_get_translation(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Matrix4x4fNMO>();
    auto const vector = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    auto const elements = native.elements_array(state, self);
    require_reference(state, vector);
    auto const translation = matrix_at(state, elements).columns[3];
    state->set_object_field(vector, native.vector3f_fields.x.word, Vector3<float>{.x = translation.x, .y = translation.y, .z = translation.z});
    state->native_method = nullptr;
}

void matrix4x4f_invert(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Matrix4x4fNMO>();
    auto const elements = native.elements_array(state, state->native_pop_reference());
    auto matrix = matrix_at(state, elements);
    auto const inverted = invert_matrix4x4_dispatched(matrix, matrix);
    set_matrix_at(state, elements, matrix);
    state->native_push_int(inverted ? 1 : 0);
    state->native_method = nullptr;
}

void matrix4x4f_mult_right(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Matrix4x4fNMO>();
    auto const other = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    auto const elements = native.elements_array(state, self);
    require_reference(state, other);
    auto const other_elements = native.elements_array(state, other);
    auto matrix = matrix_at(state, elements);
    multiply_matrix4x4_dispatched(matrix, matrix_at(state, other_elements), matrix);
    set_matrix_at(state, elements, matrix);
    state->native_method = nullptr;
}

void matrix4x4f_mult_left(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Matrix4x4fNMO>();
    auto const other = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    auto const elements = native.elements_array(state, self);
    require_reference(state, other);
    auto const other_elements = native.elements_array(state, other);
    auto matrix = matrix_at(state, elements);
    multiply_matrix4x4_dispatched(matrix_at(state, other_elements), matrix, matrix);
    set_matrix_at(state, elements, matrix);
    state->native_method = nullptr;
}

void matrix4x4f_mult_vector3_homogeneous(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Matrix4x4fNMO>();
    auto const output = state->native_pop_reference();
    auto const input = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    auto const elements = native.elements_array(state, self);
    require_reference(state, input);
    require_reference(state, output);
    Vector3<float> result;
    transform_point_matrix4x4_dispatched(matrix_at(state, elements), state->object_field<Vector3<float>>(input, native.vector3f_fields.x.word), result);
    state->set_object_field(output, native.vector3f_fields.x.word, result);
    state->native_method = nullptr;
}

void matrix4x4f_mult_vector3x3(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Matrix4x4fNMO>();
    auto const output = state->native_pop_reference();
    auto const input = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    auto const elements = native.elements_array(state, self);
    require_reference(state, input);
    require_reference(state, output);
    Vector3<float> result;
    rotate_vector_matrix4x4_dispatched(matrix_at(state, elements), state->object_field<Vector3<float>>(input, native.vector3f_fields.x.word), result);
    state->set_object_field(output, native.vector3f_fields.x.word, result);
    state->native_method = nullptr;
}

void matrix4x4f_mult_vector(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Matrix4x4fNMO>();
    auto const output = state->native_pop_reference();
    auto const input = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    auto const elements = native.elements_array(state, self);
    require_reference(state, input);
    require_reference(state, output);
    auto const result = matrix_at(state, elements) * state->object_field<Vector4<float>>(input, native.vector4f_fields.x.word);
    state->set_object_field(output, native.vector4f_fields.x.word, result);
    state->native_method = nullptr;
}
}
