#include "nolimits/orthogonal_common_view.hpp"

#include "engine/gui/scroll_view.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/common_view.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_grid_renderer.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/user_interface.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace nolimits {
namespace {
constexpr float MINIMUM_ZOOM = 0.2f;

constexpr float MAXIMUM_ZOOM = 100.0f;

constexpr float SETTLED_ZOOM_LOGARITHM = 0.00025f;
}

engine::Vector3<float> OrthogonalCommonView::camera_position() const {
    return center;
}

void OrthogonalCommonView::place_camera(engine::Vector3<float> const* position, engine::Vector3<float> const*, engine::Vector3<float> const*) {
    set_plane_center(plane_point(*position));
}

float OrthogonalCommonView::current_zoom() const {
    return zoom;
}

float OrthogonalCommonView::clamped_zoom(float value) {
    auto const upper = value > MAXIMUM_ZOOM ? MAXIMUM_ZOOM : value;
    return value < MINIMUM_ZOOM ? MINIMUM_ZOOM : upper;
}

bool OrthogonalCommonView::set_zoom(float value) {
    auto const clamped = clamped_zoom(value);
    auto const previous = zoom;
    if (clamped != previous) {
        zoom = clamped;
        view_state.level_of_detail_distance_bias = static_cast<float>(1.0 / static_cast<double>(std::max(clamped, DEFAULT_ZOOM)) * 10000.0);
        view_state.level_of_detail_distance_scale = 0;
    }
    return clamped != previous;
}

OrthogonalCommonView::OrthogonalCommonView(std::uint16_t mode, engine::Vector3<float> center_position) : center(center_position) {
    view_state.stage_mask = mode;
    view_state.level_of_detail_distance_bias = 1000.0f;
    view_state.level_of_detail_distance_scale = 0;
    orthogonal = true;
}

void OrthogonalCommonView::layout(engine::gui::Size const&, engine::gui::Size& size, engine::gui::Point& scroll) {
    size = {};
    scroll = {};
    stop_navigation();
    set_plane_center(clamped_center(plane_point(center)));
}

engine::Vector2<float> OrthogonalCommonView::world_half_extent() const {
    return {.x = 768.0f, .y = 500.0f};
}

engine::Vector2<float> OrthogonalCommonView::clamped_center(engine::Vector2<float> const& point) const {
    auto const half_extent = world_half_extent();
    return {.x = std::clamp(point.x, -half_extent.x, half_extent.x), .y = std::clamp(point.y, -half_extent.y, half_extent.y)};
}

void OrthogonalCommonView::begin_navigation() {
    if (navigating) {
        return;
    }
    target_zoom = zoom;
    target_center = plane_point(center);
    anchored = false;
    navigating = true;
}

void OrthogonalCommonView::stop_navigation() {
    navigating = false;
    anchored = false;
}

void OrthogonalCommonView::apply_navigation(float next_zoom, engine::Vector2<float> const& next_center) {
    set_zoom(next_zoom);
    set_plane_center(next_center);
}

bool OrthogonalCommonView::zoom_by(float factor, engine::Vector2<float> const* pointer_offset) {
    auto const base = navigating ? target_zoom : zoom;
    auto const next_zoom = clamped_zoom(base * factor);
    if (next_zoom == base) {
        return false;
    }
    begin_navigation();
    target_zoom = next_zoom;
    anchored = pointer_offset != nullptr;
    if (anchored) {
        auto const current = plane_point(center);
        anchor_offset = *pointer_offset;
        anchor_world = {.x = current.x + anchor_offset.x / zoom, .y = current.y + anchor_offset.y / zoom};
        target_center = clamped_center({.x = anchor_world.x - anchor_offset.x / next_zoom, .y = anchor_world.y - anchor_offset.y / next_zoom});
    }
    if (engine::gui::ScrollView::smoothing_time <= 0.0f) {
        advance_navigation(0.0f);
    }
    return true;
}

void OrthogonalCommonView::pan_by(engine::Vector2<float> const& pixels, bool smoothed) {
    if (!smoothed || engine::gui::ScrollView::smoothing_time <= 0.0f) {
        engine::Vector2<float> const shift = {.x = pixels.x / zoom, .y = pixels.y / zoom};
        auto const current = plane_point(center);
        set_plane_center(clamped_center({.x = current.x + shift.x, .y = current.y + shift.y}));
        if (navigating) {
            target_center = clamped_center({.x = target_center.x + shift.x, .y = target_center.y + shift.y});
            anchor_world = {.x = anchor_world.x + shift.x, .y = anchor_world.y + shift.y};
        }
        return;
    }
    begin_navigation();
    anchored = false;
    target_center = clamped_center({.x = target_center.x + pixels.x / target_zoom, .y = target_center.y + pixels.y / target_zoom});
}

void OrthogonalCommonView::reset(engine::Vector3<float> const& position) {
    begin_navigation();
    target_zoom = DEFAULT_ZOOM;
    target_center = clamped_center(plane_point(position));
    anchored = false;
    if (engine::gui::ScrollView::smoothing_time <= 0.0f) {
        advance_navigation(0.0f);
    }
}

bool OrthogonalCommonView::advance_navigation(float seconds) {
    if (!navigating) {
        return false;
    }
    auto const blend = engine::gui::ScrollView::smoothing_blend(seconds);
    auto const zoom_logarithm = std::log(target_zoom / zoom);
    auto const next_zoom = zoom * std::exp(zoom_logarithm * blend);
    auto const current = plane_point(center);
    engine::Vector2<float> next_center = {.x = current.x + (target_center.x - current.x) * blend, .y = current.y + (target_center.y - current.y) * blend};
    if (anchored) {
        next_center = {.x = anchor_world.x - anchor_offset.x / next_zoom, .y = anchor_world.y - anchor_offset.y / next_zoom};
    }
    next_center = clamped_center(next_center);
    auto const remaining_zoom = std::fabs(std::log(target_zoom / next_zoom));
    auto const remaining_pixels = std::hypot(target_center.x - next_center.x, target_center.y - next_center.y) * next_zoom;
    if (blend >= 1.0f || (remaining_zoom < SETTLED_ZOOM_LOGARITHM && remaining_pixels < engine::gui::ScrollView::SETTLED_SCROLL_DISTANCE)) {
        apply_navigation(target_zoom, target_center);
        stop_navigation();
        return false;
    }
    apply_navigation(next_zoom, next_center);
    return true;
}

void OrthogonalCommonView::plane_corners(engine::Vector3<float> const& position, float half_width, float half_height, float rotation,
                                          engine::Vector3<float>* corners) const {
    auto camera = view_state.camera;
    camera.rotate_locally_around_z(-engine::radians(rotation));
    auto const up = camera.rotate_vector({.x = 0.0f, .y = 1.0f, .z = 0.0f});
    auto const right = camera.rotate_vector({.x = 1.0f, .y = 0.0f, .z = 0.0f});
    auto const vertical = engine::normalized(up) * half_height;
    auto const horizontal = engine::normalized(right) * half_width;
    corners[0] = vertical + (position - horizontal);
    corners[1] = (position - horizontal) - vertical;
    corners[2] = (horizontal + position) - vertical;
    corners[3] = vertical + (horizontal + position);
}

namespace {
constexpr std::int32_t LEVEL_COUNT = 3;

void add_grid_line(EditorGridRenderer* grid, std::uint32_t color, engine::Vector3<float> const& from, engine::Vector3<float> const& to) {
    grid->add_line(color, from.x, from.y, from.z, to.x, to.y, to.z);
}
}

void OrthogonalCommonView::draw_orthogonal_grid(engine::RendererContext* context, EditorGridRenderer* grid, engine::ViewState const* grid_view_state,
                                                  std::int32_t width, std::int32_t height, float unit_scale, float horizontal_center, float vertical_center,
                                                  GridPlane const& plane) const {
    grid->configure(zoom, unit_scale);
    auto const half_width = static_cast<float>(width / 2 + 1) / zoom;
    auto const horizontal_minimum = horizontal_center - half_width;
    auto const half_height = static_cast<float>(height / 2 + 1) / zoom;
    auto const vertical_minimum = vertical_center - half_height;
    auto const horizontal_maximum = horizontal_center + half_width;
    auto const vertical_maximum = vertical_center + half_height;
    auto const pixel_offset = 0.5f / zoom;
    grid->begin(context);
    auto const vertical_minimum_double = static_cast<double>(vertical_minimum);
    auto const horizontal_minimum_double = static_cast<double>(horizontal_minimum);
    auto const vertical_maximum_double = static_cast<double>(vertical_maximum);
    auto const horizontal_maximum_double = static_cast<double>(horizontal_maximum);
    auto const pixel_offset_double = static_cast<double>(pixel_offset);
    for (std::int32_t level = 0; level != LEVEL_COUNT; ++level) {
        auto const [spacing, color, visible] = grid->level_spacing(level);
        if (!visible) {
            continue;
        }
        auto position = spacing * static_cast<double>(engine::round_to_integer(vertical_minimum_double / spacing));
        while (position < vertical_maximum_double) {
            auto const coordinate = static_cast<float>(position + pixel_offset_double);
            add_grid_line(grid, color.channels, plane.place(plane.constant, horizontal_minimum, coordinate),
                          plane.place(plane.constant, horizontal_maximum, coordinate));
            position = position + spacing;
        }
        position = spacing * static_cast<double>(engine::round_to_integer(horizontal_minimum_double / spacing));
        while (position < horizontal_maximum_double) {
            auto const coordinate = static_cast<float>(position + pixel_offset_double);
            add_grid_line(grid, color.channels, plane.place(plane.constant, coordinate, vertical_minimum),
                          plane.place(plane.constant, coordinate, vertical_maximum));
            position = position + spacing;
        }
    }
    grid->end();
    std::array<std::int32_t, 2> const size = {width, height};
    grid->draw_axes(context, grid_view_state, &center, &size, plane.axis_point.x, plane.axis_point.y, plane.axis_point.z, plane.axis_code);
}
}
