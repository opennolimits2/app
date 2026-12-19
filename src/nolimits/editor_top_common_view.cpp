#include "nolimits/editor_top_common_view.hpp"

#include "engine/scalar_math.hpp"
#include "nolimits/common_view.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_grid_renderer.hpp"
#include "nolimits/orthogonal_common_view.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/user_interface.hpp"

#include <cstdint>

namespace nolimits {
EditorTopCommonView::EditorTopCommonView() : OrthogonalCommonView(2, {.x = 0, .y = 500.2f, .z = 0}) {
    orthogonal_flag = true;
    panning_allowed = true;
    terrain_toggle_allowed = true;
}

void EditorTopCommonView::update(engine::gui::Rect const& viewport) {
    update_orthogonal(viewport, engine::radians(90.0f), 0, 550.4f);
}

char const* EditorTopCommonView::name() const {
    return "Top";
}

engine::Vector2<float> EditorTopCommonView::world_half_extent() const {
    return {.x = 768.0f, .y = 768.0f};
}

namespace {
constexpr float PLANE_HEIGHT = 500.0f;

engine::Vector3<float> place_on_top(float constant, float horizontal, float vertical) {
    return {.x = horizontal, .y = constant, .z = vertical};
}
}

void EditorTopCommonView::draw_grid(engine::RendererContext* context, EditorGridRenderer* grid, engine::ViewState const* grid_view_state, std::int32_t width,
                                      std::int32_t height, float unit_scale) {
    draw_orthogonal_grid(context, grid, grid_view_state, width, height, unit_scale, center.x, center.z,
                         {.place = place_on_top, .constant = PLANE_HEIGHT, .axis_point = {.y = PLANE_HEIGHT}, .axis_code = 0});
}
}
