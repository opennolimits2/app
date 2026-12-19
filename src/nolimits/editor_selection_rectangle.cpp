#include "nolimits/editor_selection_rectangle.hpp"

#include "engine/intersection.hpp"
#include "engine/linear_algebra.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/editor_view_render.hpp"
#include "nolimits/render_scene.hpp"

#include <array>
#include <cstddef>

namespace nolimits {
bool EditorSelectionRectangle::build_frustum(engine::Frustum* frustum) const {
    if (view == nullptr) {
        frustum->reset();
        return false;
    }
    auto const& view_state = view->active_view->view_state;
    auto const view_first_origin = transformed_point(view_state.view, first_origin);
    auto const view_second_origin = transformed_point(view_state.view, second_origin);
    auto const first_rotated = view_state.view.rotate_vector(first_direction);
    auto const second_rotated = view_state.view.rotate_vector(second_direction);
    auto const view_first_direction = engine::normalized(first_rotated);
    auto const view_second_direction = engine::normalized(second_rotated);
    engine::Plane<float> const near_plane = {.normal = {.x = 0, .y = 0, .z = 1.0f}, .offset = 0.15f};
    engine::Plane<float> const far_plane = {.normal = {.x = 0, .y = 0, .z = 1.0f}, .offset = 1536.15f};
    engine::Vector3<float> first_near;
    engine::Vector3<float> second_near;
    engine::Vector3<float> first_far;
    engine::Vector3<float> second_far;
    if (!engine::intersect_ray_with_plane(view_first_origin, view_first_direction, near_plane, first_near, nullptr)) {
        frustum->reset();
        return false;
    }
    if (!engine::intersect_ray_with_plane(view_second_origin, view_second_direction, near_plane, second_near, nullptr)) {
        frustum->reset();
        return false;
    }
    if (!engine::intersect_ray_with_plane(view_first_origin, view_first_direction, far_plane, first_far, nullptr)) {
        frustum->reset();
        return false;
    }
    if (!engine::intersect_ray_with_plane(view_second_origin, view_second_direction, far_plane, second_far, nullptr)) {
        frustum->reset();
        return false;
    }
    std::array<float, 4> const first_lanes = {first_near.x, first_near.y, first_far.x, first_far.y};
    std::array<float, 4> const second_lanes = {second_near.x, second_near.y, second_far.x, second_far.y};
    std::array<float, 4> low;
    std::array<float, 4> high;
    for (std::size_t lane = 0; lane < 4; ++lane) {
        low[lane] = first_lanes[lane] > second_lanes[lane] ? second_lanes[lane] : first_lanes[lane];
        high[lane] = second_lanes[lane] > first_lanes[lane] ? second_lanes[lane] : first_lanes[lane];
    }
    for (std::size_t lane = 0; lane < 4; ++lane) {
        if (!(high[lane] > low[lane] + 0x1p-22f)) {
            frustum->reset();
            return false;
        }
    }
    auto const near_z = first_near.z;
    auto const far_z = first_far.z;
    auto const& camera = view_state.camera;
    frustum->corners[2] = transformed_point(camera, {.x = low[0], .y = high[1], .z = near_z});
    frustum->corners[0] = transformed_point(camera, {.x = low[0], .y = low[1], .z = near_z});
    frustum->corners[1] = transformed_point(camera, {.x = high[0], .y = low[1], .z = near_z});
    frustum->corners[3] = transformed_point(camera, {.x = high[0], .y = high[1], .z = near_z});
    frustum->corners[6] = transformed_point(camera, {.x = low[2], .y = high[3], .z = far_z});
    frustum->corners[4] = transformed_point(camera, {.x = low[2], .y = low[3], .z = far_z});
    frustum->corners[5] = transformed_point(camera, {.x = high[2], .y = low[3], .z = far_z});
    frustum->corners[7] = transformed_point(camera, {.x = high[2], .y = high[3], .z = far_z});
    frustum->compute_planes();
    return true;
}
}
