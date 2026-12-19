#include "engine/scene_matrix_state.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/main_view.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/render_view.hpp"
#include "engine/view_state.hpp"

#include <array>
#include <cstddef>

namespace engine {
void SceneMatrixState::store_previous_view_projection(ViewState const& eye_state, ViewState const* pass_view_state, MainView const* view, std::size_t eye) {
    previous_view_projection = eye_state.projection;
    ASSERT(!has_flag(eye_state.flags, ViewStateFlag::translated_projection));
    previous_view_projection.translate_globally_xy(pass_view_state->sample_offset);
    Matrix4x4<float> previous_view;
    convert_to_matrix4x4(eye != 0 ? view->previous_view_second_eye : view->previous_view_first_eye, previous_view);
    multiply_matrix4x4_dispatched(previous_view_projection, previous_view, previous_view_projection);
    auto const& columns = previous_view_projection.columns;
    previous_view_projection_transposed.columns = {{
        {.x = columns[0].x, .y = columns[1].x, .z = columns[2].x, .w = columns[3].x},
        {.x = columns[0].y, .y = columns[1].y, .z = columns[2].y, .w = columns[3].y},
        {.x = columns[0].z, .y = columns[1].z, .z = columns[2].z, .w = columns[3].z},
        {.x = columns[0].w, .y = columns[1].w, .z = columns[2].w, .w = columns[3].w},
    }};
}
}
