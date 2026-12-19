#include "engine/linear_algebra.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/matrix_state.hpp"
#include "engine/program_environment.hpp"
#include "engine/scene_matrix_state.hpp"
#include "engine/vector.hpp"

#include <array>

namespace engine {
namespace {
constexpr auto SCENE_BITS = MatrixStateBit::scene_view_projection | MatrixStateBit::scene_view;

std::array<Vector4<float>, 4> transposed_rows(Matrix4x4<float> const& matrix) {
    auto const& columns = matrix.columns;
    return {{
        {.x = columns[0].x, .y = columns[1].x, .z = columns[2].x, .w = columns[3].x},
        {.x = columns[0].y, .y = columns[1].y, .z = columns[2].y, .w = columns[3].y},
        {.x = columns[0].z, .y = columns[1].z, .z = columns[2].z, .w = columns[3].z},
        {.x = columns[0].w, .y = columns[1].w, .z = columns[2].w, .w = columns[3].w},
    }};
}

void update_scene_bits(MatrixStateBit requested) {
    auto& scene = SceneMatrixState::instance();
    auto const missing = requested & ~scene.matrices.valid_bits & SCENE_BITS;
    if (missing == MatrixStateBit{}) {
        return;
    }
    if (has_flag(missing, MatrixStateBit::scene_view_projection)) {
        if (scene.matrices.projection_only) {
            scene.view_projection_state = transposed_rows(scene.matrices.model);
        } else {
            Matrix4x4<float> product;
            concatenate_matrix4x4_dispatched(scene.matrices.model, scene.matrices.model_view, product);
            scene.view_projection_state = transposed_rows(product);
        }
    }
    if (has_flag(missing, MatrixStateBit::scene_view)) {
        if (scene.matrices.projection_only) {
            scene.view_state = {{{.x = 1, .y = 0, .z = 0, .w = 0}, {.x = 0, .y = 1, .z = 0, .w = 0}, {.x = 0, .y = 0, .z = 1, .w = 0}, {.x = 0, .y = 0, .z = 0, .w = 1}}};
        } else {
            scene.view_state = transposed_rows(scene.matrices.model_view);
        }
    }
    scene.matrices.valid_bits |= missing;
}

}

void update_matrix_state(MatrixStateBit& request) {
    auto& state = *MatrixState::current();
    auto const requested = request;
    request = requested & ~SCENE_BITS;
    update_scene_bits(requested);
    auto pending = request;
    auto const derived_from_view = (!SceneMatrixState::instance().matrices.projection_only && has_flag(pending, MatrixStateBit::camera_axes)) ||
                                   (pending & (MatrixStateBit::inverse_transposed | MatrixStateBit::camera_position)) != MatrixStateBit{};
    if (derived_from_view) {
        pending |= MatrixStateBit::model_view | MatrixStateBit::inverse_model_view;
        request = pending;
    } else if ((pending & (MatrixStateBit::view_projection | MatrixStateBit::inverse_model_view)) != MatrixStateBit{}) {
        pending |= MatrixStateBit::model_view;
        request = pending;
    }
    pending &= ~state.valid_bits;
    request = pending;
    if (pending == MatrixStateBit{}) {
        return;
    }
    if (has_flag(pending, MatrixStateBit::model_view)) {
        state.update_model_view();
    }
    if (has_flag(request, MatrixStateBit::inverse_model_view)) {
        if (state.model_view_is_similarity) {
            state.model_view.invert_similarity_into(state.inverse_model_view);
        } else {
            invert_matrix4x4_dispatched(state.model_view, state.inverse_model_view);
        }
    }
    if (has_flag(request, MatrixStateBit::inverse_transposed)) {
        auto const rows = transposed_rows(state.inverse_model_view);
        state.inverse_model_view_transposed.columns = rows;
    }
    if (has_flag(request, MatrixStateBit::view_projection)) {
        concatenate_matrix4x4_dispatched(SceneMatrixState::instance().matrices.model, state.model_view, state.view_projection);
    }
    auto const finished = request;
    if (has_flag(finished, MatrixStateBit::camera_position)) {
        auto const& translation = state.inverse_model_view.columns[3];
        state.camera_position.x = translation.x;
        state.camera_position.y = translation.y;
        state.camera_position.z = translation.z;
    }
    if (has_flag(finished, MatrixStateBit::camera_axes)) {
        if (SceneMatrixState::instance().matrices.projection_only) {
            state.update_scene_axes();
        } else {
            state.set_axes_from_columns(state.inverse_model_view);
            state.negate_right_if_camera_relative();
        }
    }
    state.valid_bits |= request;
}
}
