#include "nolimits/perspective_common_view.hpp"

#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/common_view.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/play_view_controller.hpp"

#include <cmath>
#include <cstdint>

namespace nolimits {
PerspectiveCommonView::PerspectiveCommonView(std::uint16_t mode) {
    view_state.level_of_detail_distance_bias = 0;
    view_state.level_of_detail_distance_scale = 1.0f;
    view_state.stage_mask = mode;
    terrain_toggle_allowed = true;
}

engine::Vector3<float> PerspectiveCommonView::camera_position() const {
    if (controller == nullptr) {
        return {};
    }
    controller->compute_camera();
    return controller->camera_position;
}

void PerspectiveCommonView::rotate(float yaw_delta, float pitch_delta) {
    if (controller == nullptr) {
        return;
    }
    controller->rotate(yaw_delta, pitch_delta);
}

bool PerspectiveCommonView::move(float time_step, bool enabled) {
    if (controller == nullptr) {
        return false;
    }
    return controller->move(time_step, enabled);
}

void PerspectiveCommonView::place_camera(engine::Vector3<float> const* position, engine::Vector3<float> const* direction, engine::Vector3<float> const* up) {
    if (controller == nullptr) {
        return;
    }
    controller->place_camera(position, direction, up);
}

void PerspectiveCommonView::layout(engine::gui::Size const&, engine::gui::Size& size, engine::gui::Point& scroll) {
    size = {};
    scroll = {};
}

void PerspectiveCommonView::plane_corners(engine::Vector3<float> const& position, float half_width, float half_height, float rotation,
                                           engine::Vector3<float>* corners) const {
    engine::Matrix4x3rm<float> placement;
    placement.set_rotation_around_y(-engine::radians(rotation));
    placement.set_translation(position);
    corners[0] = placement.transform_point({.x = -half_width, .y = 0.0f, .z = -half_height});
    corners[1] = placement.transform_point({.x = -half_width, .y = 0.0f, .z = half_height});
    corners[2] = placement.transform_point({.x = half_width, .y = 0.0f, .z = half_height});
    corners[3] = placement.transform_point({.x = half_width, .y = 0.0f, .z = -half_height});
}

void PerspectiveCommonView::set_field_of_view(float value) {
    auto const upper = std::fmin(value, 90.0f);
    field_of_view = value > 30.0f ? upper : 30.0f;
}

bool PerspectiveCommonView::set_zoom(float) {
    return false;
}

char const* PerspectiveCommonView::name() const {
    return "Perspective";
}
}
