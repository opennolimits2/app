#include "engine/matrix_state.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/inverse_square_root.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/program_environment.hpp"
#include "engine/scene_matrix_state.hpp"
#include "engine/vector.hpp"

#include <cmath>

namespace engine {
namespace {
float squared_length(float x, float y, float z) {
    auto const square_y = y * y;
    return z * z + (x * x + square_y);
}

void normalize_in_place(Vector3<float>& vector) {
    auto const x = vector.x;
    auto const y = vector.y;
    auto const z = vector.z;
    auto const scale = fast_inverse_square_root(squared_length(x, y, z));
    vector.x = x * scale;
    vector.y = y * scale;
    vector.z = z * scale;
}
}

void MatrixState::set_axes_from_columns(Matrix4x4<float> const& inverse) {
    auto const& right_column = inverse.columns[0];
    auto const& up_column = inverse.columns[1];
    auto const right_scale = fast_inverse_square_root(squared_length(right_column.x, right_column.y, right_column.z));
    auto const up_scale = fast_inverse_square_root(squared_length(up_column.x, up_column.y, up_column.z));
    up.y = up_column.y * up_scale;
    up.z = up_column.z * up_scale;
    right.x = right_column.x * right_scale;
    right.y = right_column.y * right_scale;
    right.z = right_column.z * right_scale;
    up.x = up_column.x * up_scale;
}

void MatrixState::negate_right_if_camera_relative() {
    if (!SceneMatrixState::instance().matrices.camera_relative) {
        return;
    }
    auto const z = right.z;
    right.x = -right.x;
    right.y = -right.y;
    right.z = -z;
}

void MatrixState::update_scene_axes() {
    auto& scene = SceneMatrixState::instance();
    Matrix4x4<float> inverse;
    if (this == &MatrixState::object()) {
        Matrix4x4<float> combined;
        concatenate_matrix4x4_dispatched(scene.matrices.model, MatrixState::object().model, combined);
        invert_matrix4x4_dispatched(combined, inverse);
    } else {
        invert_matrix4x4_dispatched(scene.matrices.model, inverse);
    }
    auto const& view_column = inverse.columns[2];
    auto const scale = fast_inverse_square_root(squared_length(view_column.x, view_column.y, view_column.z));
    Vector3<float> const forward = {.x = scale * -view_column.x, .y = -view_column.y * scale, .z = -view_column.z * scale};
    if (!(std::fabs(forward.y) <= 0.99f)) {
        set_axes_from_columns(inverse);
        negate_right_if_camera_relative();
        return;
    }
    up = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
    cross_dispatched(up, forward, right);
    normalize_in_place(right);
    cross_dispatched(forward, right, up);
    normalize_in_place(up);
    negate_right_if_camera_relative();
}

void MatrixState::update_model_view() {
    ASSERT(this == &MatrixState::object());
    auto& scene = SceneMatrixState::instance();
    if (scene.matrices.projection_only) {
        model_view = model;
        return;
    }
    if (scene.matrices.model_view_is_similarity && camera_relative) {
        model_view_is_similarity = true;
        multiply_affine_matrix4x4_dispatched(scene.matrices.model_view, model, model_view);
        return;
    }
    model_view_is_similarity = false;
    concatenate_matrix4x4_dispatched(scene.matrices.model_view, model, model_view);
}

MatrixState& MatrixState::object() {
    static MatrixState state = [] {
        auto initial = MatrixState::initial();
        initial.projection_only = false;
        initial.camera_relative = true;
        return initial;
    }();
    return state;
}

MatrixState*& MatrixState::current() {
    static MatrixState* state = nullptr;
    return state;
}
}
