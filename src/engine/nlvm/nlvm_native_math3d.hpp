#pragma once

#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

void transform_point_matrix4x4_dispatched(Matrix4x4<float> const& matrix, Vector3<float> const& point, Vector3<float>& result);

}

namespace engine::nlvm::native::nlvm_::math3d {

void vector3f_set_zero(VMState* state, RuntimeMethod const* method);
void vector3f_set_vector(VMState* state, RuntimeMethod const* method);
void vector3f_set_scalar(VMState* state, RuntimeMethod const* method);
void vector3f_set_components(VMState* state, RuntimeMethod const* method);
void vector3f_add_vector(VMState* state, RuntimeMethod const* method);
void vector3f_add_scalar(VMState* state, RuntimeMethod const* method);
void vector3f_sub_vector(VMState* state, RuntimeMethod const* method);
void vector3f_sub_scalar(VMState* state, RuntimeMethod const* method);
void vector3f_mul_vector(VMState* state, RuntimeMethod const* method);
void vector3f_mul_scalar(VMState* state, RuntimeMethod const* method);
void vector3f_div_vector(VMState* state, RuntimeMethod const* method);
void vector3f_div_scalar(VMState* state, RuntimeMethod const* method);
void vector3f_normalize(VMState* state, RuntimeMethod const* method);
void vector3f_cross(VMState* state, RuntimeMethod const* method);
void vector3f_dot(VMState* state, RuntimeMethod const* method);
void vector3f_length(VMState* state, RuntimeMethod const* method);
void vector3f_sqr_length(VMState* state, RuntimeMethod const* method);
void vector3f_distance(VMState* state, RuntimeMethod const* method);
void vector3f_sqr_distance(VMState* state, RuntimeMethod const* method);
void vector3f_lerp(VMState* state, RuntimeMethod const* method);

void vector4f_set_zero(VMState* state, RuntimeMethod const* method);
void vector4f_set_vector(VMState* state, RuntimeMethod const* method);
void vector4f_set_vector3f_and_w(VMState* state, RuntimeMethod const* method);
void vector4f_set_scalar(VMState* state, RuntimeMethod const* method);
void vector4f_set_components(VMState* state, RuntimeMethod const* method);
void vector4f_add_vector(VMState* state, RuntimeMethod const* method);
void vector4f_add_scalar(VMState* state, RuntimeMethod const* method);
void vector4f_sub_vector(VMState* state, RuntimeMethod const* method);
void vector4f_sub_scalar(VMState* state, RuntimeMethod const* method);
void vector4f_mul_vector(VMState* state, RuntimeMethod const* method);
void vector4f_mul_scalar(VMState* state, RuntimeMethod const* method);
void vector4f_div_vector(VMState* state, RuntimeMethod const* method);
void vector4f_div_scalar(VMState* state, RuntimeMethod const* method);
void vector4f_lerp(VMState* state, RuntimeMethod const* method);
void vector4f_dot(VMState* state, RuntimeMethod const* method);

void matrix4x4f_init_identity(VMState* state, RuntimeMethod const* method);
void matrix4x4f_init_matrix(VMState* state, RuntimeMethod const* method);
void matrix4x4f_init_scale_components(VMState* state, RuntimeMethod const* method);
void matrix4x4f_init_scale_vector(VMState* state, RuntimeMethod const* method);
void matrix4x4f_init_translation_components(VMState* state, RuntimeMethod const* method);
void matrix4x4f_init_translation_vector(VMState* state, RuntimeMethod const* method);
void matrix4x4f_init_x_rotation(VMState* state, RuntimeMethod const* method);
void matrix4x4f_init_y_rotation(VMState* state, RuntimeMethod const* method);
void matrix4x4f_init_z_rotation(VMState* state, RuntimeMethod const* method);
void matrix4x4f_get_translation(VMState* state, RuntimeMethod const* method);
void matrix4x4f_invert(VMState* state, RuntimeMethod const* method);
void matrix4x4f_mult_right(VMState* state, RuntimeMethod const* method);
void matrix4x4f_mult_left(VMState* state, RuntimeMethod const* method);
void matrix4x4f_mult_vector3_homogeneous(VMState* state, RuntimeMethod const* method);
void matrix4x4f_mult_vector3x3(VMState* state, RuntimeMethod const* method);
void matrix4x4f_mult_vector(VMState* state, RuntimeMethod const* method);

}
