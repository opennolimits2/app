#include "engine/projection.hpp"

#include "engine/log_function.hpp"

#include <cstdint>

namespace engine {

void texture_bias_matrix(Matrix4x4<float>& matrix, float depth_bias, std::int32_t width, std::int32_t height) {
    auto const zero_to_one = depth_range_zero_to_one();
    auto const upper_left = texture_origin_upper_left();
    if (zero_to_one != upper_left) {
        log_error("%s\n", "unsupported renderer format");
        return;
    }
    if (!zero_to_one) {
        matrix.columns = {{
            {0.5f, 0, 0, 0},
            {0, 0.5f, 0, 0},
            {0, 0, 0.5f, 0},
            {0.5f, 0.5f, depth_bias + 0.5f, 1},
        }};
        return;
    }
    auto horizontal_offset = 0.5f;
    auto vertical_offset = 0.5f;
    if (half_texel_offset()) {
        if (width >= 1) {
            horizontal_offset = 0.5f / static_cast<float>(width) + 0.5f;
        }
        if (height >= 1) {
            vertical_offset = 0.5f / static_cast<float>(height) + 0.5f;
        }
    }
    matrix.columns = {{
        {0.5f, 0, 0, 0},
        {0, -0.5f, 0, 0},
        {0, 0, 1, 0},
        {horizontal_offset, vertical_offset, depth_bias, 1},
    }};
}

void set_orthographic_projection(Matrix4x4<float>& matrix, float left, float right, float bottom, float top, float near, float far) {
    if (depth_range_zero_to_one()) {
        matrix.set_orthographic_zero_to_one_depth(left, right, bottom, top, near, far);
        return;
    }
    matrix.set_orthographic(left, right, bottom, top, near, far);
}

void set_frustum_projection(Vector4<float> const& tangents, Matrix4x4<float>& matrix, float near, float far) {
    if (depth_range_zero_to_one()) {
        matrix.set_frustum_from_tangents_zero_to_one_depth(tangents.x, tangents.y, tangents.z, tangents.w, near, far);
        return;
    }
    matrix.set_frustum_from_tangents(tangents.x, tangents.y, tangents.z, tangents.w, near, far);
}

}
