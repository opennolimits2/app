#include "nolimits/common_view.hpp"

#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/aspect_ratio.hpp"
#include "nolimits/editor_back_common_view.hpp"
#include "nolimits/editor_front_common_view.hpp"
#include "nolimits/editor_left_common_view.hpp"
#include "nolimits/editor_right_common_view.hpp"
#include "nolimits/editor_top_common_view.hpp"
#include "nolimits/orthogonal_common_view.hpp"
#include "nolimits/perspective_common_view.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/play_view_controller.hpp"

#include <cmath>
#include <cstdint>

namespace nolimits {
namespace {
constexpr float NEAR_DISTANCE = 0.1f;
constexpr float SIDE_FAR_DISTANCE = 1536.4f;
constexpr float PROJECTION_EPSILON = 0x1p-22f;

}

void OrthogonalCommonView::update_orthogonal(engine::gui::Rect const& viewport, float rotation_x, float rotation_y, float far_distance) {
    auto const aspect = aspect_ratio(AspectRatio::automatic, viewport.width, viewport.height);
    auto matrix = engine::Matrix4x3rm<float>::identity();
    if (rotation_x != 0) {
        matrix.rotate_locally_around_x(rotation_x);
    }
    if (rotation_y != 0) {
        matrix.rotate_locally_around_y(rotation_y);
    }
    matrix.translate_locally(-center.x, -center.y, -center.z);
    auto const height = static_cast<float>(viewport.height) / zoom;
    auto const extent = static_cast<double>(height);
    auto const lower = extent * -0.5;
    auto const widened = static_cast<double>(aspect);
    auto const upper = extent * 0.5;
    view_state.set_orthographic(static_cast<float>(lower * widened), static_cast<float>(upper * widened), static_cast<float>(lower),
                                static_cast<float>(upper), NEAR_DISTANCE, far_distance);
    std::uint8_t const matrix_properties = 1;
    view_state.set_view(matrix, matrix_properties);
    view_state.viewport = {viewport.x, viewport.y, viewport.width, viewport.height};
}

CommonView::~CommonView() = default;

bool CommonView::is_orthogonal() const {
    return orthogonal;
}

void CommonView::view_plane(engine::Plane<float>* plane) const {
    *plane = view_state.clip_planes.planes[0];
}

engine::Vector3<double> CommonView::projected_position(engine::Vector3<double> const& position) const {
    engine::Vector3<float> point = {.x = static_cast<float>(position.x), .y = static_cast<float>(position.y), .z = static_cast<float>(position.z)};
    project_to_near_plane(point);
    return {.x = static_cast<double>(point.x), .y = static_cast<double>(point.y), .z = static_cast<double>(point.z)};
}

bool CommonView::project_to_near_plane(engine::Vector3<float>& point) const {
    if (orthogonal) {
        auto const& plane = view_state.clip_planes.planes[0];
        auto const distance = plane.offset + engine::dot(plane.normal, point);
        auto const offset = plane.normal * distance;
        point = point - offset;
        return true;
    }
    auto const homogeneous = view_state.view.transform_homogeneous({.x = point.x, .y = point.y, .z = point.z, .w = 1.0f});
    auto const clip = view_state.projection * homogeneous;
    auto const negative_w = -clip.w;
    auto const inside = clip.x >= negative_w && clip.x <= clip.w && clip.y >= negative_w && clip.y <= clip.w && clip.z >= negative_w &&
                        clip.z <= clip.w && std::fabs(clip.w) > PROJECTION_EPSILON;
    if (!inside) {
        return false;
    }
    engine::Vector4<float> const near_point = {.x = clip.x / clip.w, .y = clip.y / clip.w, .z = -1.0f, .w = 1.0f};
    engine::Matrix4x4<float> inverse_projection;
    engine::invert_matrix4x4_dispatched(view_state.projection, inverse_projection);
    auto const camera_space = inverse_projection * near_point;
    auto const world = view_state.camera.transform_homogeneous(camera_space);
    if (!(std::fabs(world.w) > PROJECTION_EPSILON)) {
        return false;
    }
    point = {.x = world.x / world.w, .y = world.y / world.w, .z = world.z / world.w};
    return true;
}

void CommonView::draw_grid(engine::RendererContext*, EditorGridRenderer*, engine::ViewState const*, std::int32_t, std::int32_t, float) {}

void CommonView::place_camera(engine::Vector3<float> const*, engine::Vector3<float> const*, engine::Vector3<float> const*) {}

bool CommonView::move(float, bool) {
    return false;
}

void CommonView::set_field_of_view(float) {}

float CommonView::current_zoom() const {
    return 0;
}

bool CommonView::set_zoom(float) {
    return false;
}

engine::Vector2<float> EditorTopCommonView::plane_point(engine::Vector3<float> const& point) const {
    return {.x = point.x, .y = -point.z};
}

void EditorTopCommonView::set_plane_center(engine::Vector2<float> const& point) {
    center.x = point.x;
    center.z = -point.y;
}

void EditorFrontCommonView::update(engine::gui::Rect const& viewport) {
    update_orthogonal(viewport, 0, 0, SIDE_FAR_DISTANCE);
}

engine::Vector2<float> EditorFrontCommonView::plane_point(engine::Vector3<float> const& point) const {
    return {.x = point.x, .y = point.y};
}

void EditorFrontCommonView::set_plane_center(engine::Vector2<float> const& point) {
    center.x = point.x;
    center.y = point.y;
}

void EditorBackCommonView::update(engine::gui::Rect const& viewport) {
    update_orthogonal(viewport, 0, engine::radians(180.0f), SIDE_FAR_DISTANCE);
}

engine::Vector2<float> EditorBackCommonView::plane_point(engine::Vector3<float> const& point) const {
    return {.x = -point.x, .y = point.y};
}

void EditorBackCommonView::set_plane_center(engine::Vector2<float> const& point) {
    center.x = -point.x;
    center.y = point.y;
}

void EditorLeftCommonView::update(engine::gui::Rect const& viewport) {
    update_orthogonal(viewport, 0, engine::radians(90.0f), SIDE_FAR_DISTANCE);
}

engine::Vector2<float> EditorLeftCommonView::plane_point(engine::Vector3<float> const& point) const {
    return {.x = point.z, .y = point.y};
}

void EditorLeftCommonView::set_plane_center(engine::Vector2<float> const& point) {
    center.z = point.x;
    center.y = point.y;
}

void EditorRightCommonView::update(engine::gui::Rect const& viewport) {
    update_orthogonal(viewport, 0, -engine::radians(90.0f), SIDE_FAR_DISTANCE);
}

engine::Vector2<float> EditorRightCommonView::plane_point(engine::Vector3<float> const& point) const {
    return {.x = -point.z, .y = point.y};
}

void EditorRightCommonView::set_plane_center(engine::Vector2<float> const& point) {
    center.z = -point.x;
    center.y = point.y;
}

void PerspectiveCommonView::update(engine::gui::Rect const& viewport) {
    auto const aspect = aspect_ratio(AspectRatio::automatic, viewport.width, viewport.height);
    auto const angle = static_cast<float>(engine::radians(static_cast<double>(field_of_view)));
    auto const tangent = std::tan(angle * 0.5f);
    auto const widened = aspect * tangent;
    engine::Vector4<float> const tangents = {.x = widened, .y = widened, .z = tangent, .w = tangent};
    engine::Matrix4x3rm<float> matrix;
    std::uint8_t matrix_properties = 0;
    if (controller == nullptr) {
        matrix = engine::Matrix4x3rm<float>::identity();
        matrix_properties = 1;
    } else {
        controller->compute_camera();
        matrix = controller->camera_matrix;
        matrix_properties = static_cast<std::uint8_t>(controller->camera_valid);
        if (matrix_properties != 0) {
            matrix.invert_rigid();
        } else {
            auto const camera = controller->camera_matrix;
            camera.invert_affine_into(matrix);
        }
    }
    view_state.set_perspective(tangents, tangents, NEAR_DISTANCE, 2200.0f);
    view_state.set_view(matrix, matrix_properties);
    view_state.viewport = {viewport.x, viewport.y, viewport.width, viewport.height};
}

}
