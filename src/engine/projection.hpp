#pragma once

#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"

#include <cstdint>

namespace engine {

bool depth_range_zero_to_one();

bool texture_origin_upper_left();

bool half_texel_offset();

void texture_bias_matrix(Matrix4x4<float>& matrix, float depth_bias, std::int32_t width, std::int32_t height);

void set_orthographic_projection(Matrix4x4<float>& matrix, float left, float right, float bottom, float top, float near, float far);

void set_frustum_projection(Vector4<float> const& tangents, Matrix4x4<float>& matrix, float near, float far);

}
