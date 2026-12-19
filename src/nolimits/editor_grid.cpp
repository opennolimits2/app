#include "nolimits/editor_grid_renderer.hpp"

#include "nolimits/editor.hpp"
#include "nolimits/user_interface.hpp"

#include <cstdint>

namespace nolimits {

namespace {

constexpr float PLANE_DISTANCE = 768.0f;

engine::Vector3<float> place_on_front(float constant, float horizontal, float vertical) {
    return {.x = horizontal, .y = vertical, .z = constant};
}

engine::Vector3<float> place_on_side(float constant, float horizontal, float vertical) {
    return {.x = constant, .y = vertical, .z = horizontal};
}

}

void EditorFrontCommonView::draw_grid(engine::RendererContext* context, EditorGridRenderer* grid, engine::ViewState const* grid_view_state,
                                        std::int32_t width, std::int32_t height, float unit_scale) {
    draw_orthogonal_grid(context, grid, grid_view_state, width, height, unit_scale, center.x, center.y,
                         {.place = place_on_front, .constant = PLANE_DISTANCE, .axis_point = {.z = PLANE_DISTANCE}, .axis_code = 4});
}

void EditorBackCommonView::draw_grid(engine::RendererContext* context, EditorGridRenderer* grid, engine::ViewState const* grid_view_state, std::int32_t width,
                                       std::int32_t height, float unit_scale) {
    draw_orthogonal_grid(context, grid, grid_view_state, width, height, unit_scale, center.x, center.y,
                         {.place = place_on_front, .constant = -PLANE_DISTANCE, .axis_point = {.z = -PLANE_DISTANCE}, .axis_code = 3});
}

void EditorLeftCommonView::draw_grid(engine::RendererContext* context, EditorGridRenderer* grid, engine::ViewState const* grid_view_state, std::int32_t width,
                                       std::int32_t height, float unit_scale) {
    draw_orthogonal_grid(context, grid, grid_view_state, width, height, unit_scale, center.z, center.y,
                         {.place = place_on_side, .constant = -PLANE_DISTANCE, .axis_point = {.x = -PLANE_DISTANCE}, .axis_code = 1});
}

void EditorRightCommonView::draw_grid(engine::RendererContext* context, EditorGridRenderer* grid, engine::ViewState const* grid_view_state,
                                        std::int32_t width, std::int32_t height, float unit_scale) {
    draw_orthogonal_grid(context, grid, grid_view_state, width, height, unit_scale, center.z, center.y,
                         {.place = place_on_side, .constant = PLANE_DISTANCE, .axis_point = {.x = PLANE_DISTANCE}, .axis_code = 2});
}

}
