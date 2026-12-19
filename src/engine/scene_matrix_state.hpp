#pragma once

#include "engine/flags.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/matrix_state.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>

namespace engine {
struct MainView;
struct ViewState;

struct SceneMatrixState {
    MatrixState matrices;
    Matrix4x4<float> projection;
    std::array<Vector4<float>, 4> view_projection_state;
    std::array<Vector4<float>, 4> view_state;
    Matrix4x4<float> previous_view_projection;
    Matrix4x4<float> previous_view_projection_transposed;

    static SceneMatrixState& instance();
    void store_previous_view_projection(ViewState const& eye_state, ViewState const* pass_view_state, MainView const* view, std::size_t eye);
};
}
