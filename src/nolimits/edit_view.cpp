#include "nolimits/edit_view.hpp"

#include "engine/allege.hpp"
#include "engine/clip_planes.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/gui/button_view.hpp"
#include "engine/gui/check_box_view.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/scroll_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/intersection.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/octree.hpp"
#include "engine/render_buffer.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/system.hpp"
#include "engine/view_state.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/common_view.hpp"
#include "nolimits/edit_object_bounds_message.hpp"
#include "nolimits/edit_object_draw_object.hpp"
#include "nolimits/edit_object_pick_object_message.hpp"
#include "nolimits/edit_object_visible_indices_message.hpp"
#include "nolimits/edit_view_content.hpp"
#include "nolimits/edit_view_frame.hpp"
#include "nolimits/edit_view_input.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_perspective_common_view.hpp"
#include "nolimits/editor_pick_region.hpp"
#include "nolimits/editor_top_common_view.hpp"
#include "nolimits/editor_track_common_view.hpp"
#include "nolimits/editor_view_render.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/orthogonal_common_view.hpp"
#include "nolimits/park.hpp"
#include "nolimits/play_frame.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/registered_object.hpp"
#include "nolimits/render_scene.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/view_origin.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace nolimits {
namespace {
constexpr float DEFAULT_ZOOM_FACTOR = 1.2f;
constexpr float WHEEL_ZOOM_FACTOR_PER_NOTCH = 1.1f;
constexpr float PERSPECTIVE_ZOOM_STEP = 13.0f;

engine::Matrix4x3rm<float> camera_rotation(engine::ViewState const& view_state) {
    auto rotation = view_state.view;
    rotation.transpose_rotation();
    rotation.rows[0][3] = 0;
    rotation.rows[1][3] = 0;
    rotation.rows[2][3] = 0;
    return rotation;
}

bool normalize_ray(engine::Vector3<float>& direction) {
    auto const length_squared = engine::dot(direction, direction);
    if (!(length_squared > std::numeric_limits<float>::min())) {
        return false;
    }
    auto const length = std::sqrt(length_squared);
    if (length < 0x1p-22f) {
        direction = {};
        return true;
    }
    auto const inverse = 1.0f / length;
    direction = {.x = direction.x * inverse, .y = direction.y * inverse, .z = direction.z * inverse};
    return true;
}
}

bool EditView::pick_ray(float x, float y, engine::Vector3<float>& origin, engine::Vector3<float>& direction) const {
    auto const* view = active_view;
    auto const rotation = camera_rotation(view->view_state);
    origin = view->view_state.camera_position;
    direction = {.x = 0, .y = 0, .z = -1.0f};
    if (!has_flag(view->view_state.flags, engine::ViewStateFlag::orthographic)) {
        auto const size = content_view->rect;
        if (!(size.width > 0 && size.height > 0)) {
            return false;
        }
        auto const& tangents = view->view_state.secondary_tangents;
        auto const vertical_tangent = tangents.z < tangents.w ? tangents.w : tangents.z;
        auto const horizontal_tangent = tangents.x < tangents.y ? tangents.y : tangents.x;
        auto const horizontal_ratio = static_cast<double>(x / static_cast<float>(size.width));
        auto const vertical_ratio = static_cast<double>(y / static_cast<float>(size.height));
        auto const horizontal_offset = (horizontal_ratio + -0.5) * static_cast<double>(horizontal_tangent);
        auto const vertical_offset = (vertical_ratio + -0.5) * static_cast<double>(-vertical_tangent);
        direction.x = static_cast<float>(horizontal_offset + horizontal_offset);
        direction.y = static_cast<float>(vertical_offset + vertical_offset);
        engine::Vector3<float> rotated;
        engine::transform_point_matrix4x3rm_dispatched(rotation, direction, rotated);
        direction = rotated;
        return normalize_ray(direction);
    }
    ASSERT(active_view->orthogonal);
    if (scroll_view == nullptr || content_view == nullptr) {
        return false;
    }
    auto const scroll = scroll_view->child_origin;
    engine::gui::Rect visible;
    if (!content_view->visible_rect(&visible)) {
        return false;
    }
    auto const vertical_pixel = static_cast<float>(scroll.y) + y;
    auto const horizontal_pixel = static_cast<float>(scroll.x) + x;
    auto const horizontal_numerator = horizontal_pixel - static_cast<float>(visible.width) * 0.5f;
    engine::Vector3<float> local;
    local.x = horizontal_numerator / active_view->current_zoom();
    auto const negative_height = -static_cast<float>(visible.height);
    auto const vertical_numerator = -(negative_height * 0.5f) - vertical_pixel;
    local.y = vertical_numerator / active_view->current_zoom();
    local.z = 0;
    auto const local_rotation = camera_rotation(view->view_state);
    engine::Vector3<float> offset;
    engine::transform_point_matrix4x3rm_dispatched(local_rotation, local, offset);
    origin = offset + origin;
    engine::Vector3<float> rotated;
    engine::transform_point_matrix4x3rm_dispatched(rotation, direction, rotated);
    direction = rotated;
    return normalize_ray(direction);
}

void EditView::zoom_in(float amount, engine::gui::Point const* anchor) {
    if (active_view->orthogonal) {
        auto const factor = amount != 0.0f ? amount + 1.0f : DEFAULT_ZOOM_FACTOR;
        if (!zoom_orthogonal(factor, anchor)) {
            return;
        }
    } else {
        auto const step = amount != 0.0f ? amount * PERSPECTIVE_ZOOM_STEP : 1.0f;
        set_field_of_view(field_of_view - step);
    }
    invalidate_area(nullptr);
    invalidated = 1;
}

void EditView::zoom_out(float amount, engine::gui::Point const* anchor) {
    if (active_view->orthogonal) {
        auto const factor = amount != 0.0f ? amount + 1.0f : DEFAULT_ZOOM_FACTOR;
        if (!zoom_orthogonal(1.0f / factor, anchor)) {
            return;
        }
    } else {
        auto const step = amount != 0.0f ? amount * PERSPECTIVE_ZOOM_STEP : 1.0f;
        set_field_of_view(step + field_of_view);
    }
    invalidate_area(nullptr);
    invalidated = 1;
}

OrthogonalCommonView* EditView::active_orthogonal_view() const {
    if (active_view == nullptr || !active_view->orthogonal) {
        return nullptr;
    }
    return static_cast<OrthogonalCommonView*>(active_view);
}

bool EditView::pointer_offset(engine::gui::Point const& point, engine::Vector2<float>& offset) const {
    engine::gui::Rect visible;
    if (content_view == nullptr || !content_view->visible_rect(&visible)) {
        return false;
    }
    offset = {.x = static_cast<float>(point.x - visible.x) - static_cast<float>(visible.width) * 0.5f,
              .y = static_cast<float>(visible.height) * 0.5f - static_cast<float>(point.y - visible.y)};
    return true;
}

void EditView::navigation_changed() {
    auto const* const view = active_orthogonal_view();
    set_animated(view != nullptr && view->navigating);
    invalidate_area(nullptr);
    invalidated = 1;
}

void EditView::update(std::int32_t, float delta) {
    if (auto* const view = active_orthogonal_view(); view != nullptr) {
        view->advance_navigation(delta);
    }
    navigation_changed();
}

bool EditView::zoom_orthogonal(float factor, engine::gui::Point const* anchor) {
    auto* const view = active_orthogonal_view();
    engine::Vector2<float> offset;
    auto const anchored = anchor != nullptr && pointer_offset(*anchor, offset);
    if (!view->zoom_by(factor, anchored ? &offset : nullptr)) {
        return false;
    }
    navigation_changed();
    return true;
}

void EditView::pan_orthogonal(engine::Vector2<float> const& pixels, bool smoothed) {
    auto* const view = active_orthogonal_view();
    if (view == nullptr) {
        return;
    }
    view->pan_by(pixels, smoothed);
    navigation_changed();
}

bool EditView::reset_view() {
    auto* const view = active_orthogonal_view();
    auto const* const park = Editor::current_park();
    if (view == nullptr || park == nullptr) {
        return false;
    }
    view->reset(park->start_view_origin().position);
    navigation_changed();
    return true;
}

void EditView::set_field_of_view(float value) {
    auto const upper = std::fmin(value, 90.0f);
    field_of_view = value > 30.0f ? upper : 30.0f;
    if (active_view == nullptr) {
        return;
    }
    active_view->set_field_of_view(value);
}

EditView::EditView(std::int32_t view_index) {
    shortcut_mask = 0;
    shortcut_extra = 0;
    drag_anchor = {.x = 0, .y = 0};
    field_of_view = 60.0f;
    index = view_index;
    active_view = &top_view;
    invalidated = 0;
    dragging = 0;
    dragged = false;
    view_mode.mode = EditorViewType::top;
    view_mode.spline_view_mode = SplineViewMode::none;
    view_mode.grid = 1;
    view_mode.snap = 0;
    view_mode.local = 0;
    variant_mask = 0;
    shortcut_extra = 0;
    update_layer_mask();
    enabled = false;
    apply_current_skin();
}

void EditView::update_layer_mask() {
    auto layers = EditViewLayer::always_shown;
    switch (view_mode.spline_view_mode) {
    case SplineViewMode::none:
        break;
    case SplineViewMode::spline:
        layers |= EditViewLayer::spline;
        break;
    case SplineViewMode::blocks:
        layers |= EditViewLayer::blocks;
        break;
    case SplineViewMode::radius_comb_xy:
        layers |= EditViewLayer::radius_comb_xy;
        break;
    case SplineViewMode::radius_comb_single:
        layers |= EditViewLayer::radius_comb_single;
        break;
    case SplineViewMode::speed_comb:
        layers |= EditViewLayer::speed_comb;
        break;
    case SplineViewMode::g_force_comb:
        layers |= EditViewLayer::g_force_comb;
        break;
    case SplineViewMode::time_comb:
        layers |= EditViewLayer::time_comb;
        break;
    }
    auto terrain = draw_options.terrain;
    if (active_view != nullptr && !active_view->terrain_toggle_allowed) {
        terrain = active_view->terrain_always_drawn;
    }
    layers = with_flag(layers, EditViewLayer::terrain, terrain);
    layers = with_flag(layers, EditViewLayer::control_polygon, draw_options.control_polygon);
    layers = with_flag(layers, EditViewLayer::track, draw_options.wireframe_track);
    layers = with_flag(layers, EditViewLayer::vertices, draw_options.vertices);
    layers = with_flag(layers, EditViewLayer::roll_points, draw_options.roll_points);
    layers = with_flag(layers, EditViewLayer::separators, draw_options.separators);
    layers = with_flag(layers, EditViewLayer::additional_points, draw_options.additional);
    layers = with_flag(layers, EditViewLayer::scenery, draw_options.scenery);
    layers = with_flag(layers, EditViewLayer::paths, draw_options.spaths);
    if (draw_options.supports) {
        layers |= EditViewLayer::supports;
        layers = with_flag(layers, EditViewLayer::support_nodes, draw_options.support_nodes);
    }
    shortcut_mask = static_cast<std::uint32_t>(layers);
    shortcut_extra = ~std::uint32_t{2} | (static_cast<std::uint32_t>(draw_options.overlay) << 1);
}

EditView::~EditView() {
    active_view = nullptr;
    offscreen_frame_buffer.reset();
    field_of_view_slider.reset();
    field_of_view_label.reset();
    spline_view_mode_combo_box.reset();
    reset_view_button.reset();
    display_button.reset();
    local_check_box.reset();
    snap_check_box.reset();
    snap_angle_field.reset();
    snap_distance_field.reset();
    view_mode_combo_box.reset();
    scroll_view.reset();
    content_view.reset();
    frame_view.reset();
}

void EditView::anchor(engine::gui::View& view, std::int32_t x) {
    view.has_focus_position = true;
    view.focus_position = {.x = x, .y = 0};
}

void EditView::place_in_row(engine::gui::View& view, std::int32_t x, std::int32_t width) const {
    auto const height = view.default_size.height;
    engine::gui::set_rect(view, {.x = x, .y = (row_height - height) / 2, .width = width, .height = height});
}

void EditView::layout_controls() {
    using engine::gui::scaled;
    auto const control_height = std::max(view_mode_combo_box->default_size.height, display_button->default_size.height);
    row_height = scaled(2) + std::max(control_height, 0);
    scroll_view->set_attachment({.left = true, .right = true, .top = true, .bottom = true, .top_margin = row_height});
    auto label_offset = row_height - snap_distance_unit_label->default_size.height;
    label_offset = label_offset + (label_offset < 0 ? 1 : 0);
    auto const label_y = scaled(2) + label_offset / 2;
    auto const place_label = [label_y](engine::gui::View& label, std::int32_t x) {
        engine::gui::set_rect(label, {.x = x, .y = label_y, .width = label.rect.width, .height = label.rect.height});
    };
    auto const local_x = scaled(2);
    anchor(*local_check_box, local_x);
    place_in_row(*local_check_box, local_x, scaled(50));
    auto const snap_x = local_check_box->rect.width + local_x + scaled(10);
    anchor(*snap_check_box, snap_x);
    place_in_row(*snap_check_box, snap_x, scaled(50));
    auto const distance_x = snap_check_box->rect.width + snap_x;
    anchor(*snap_distance_field, distance_x);
    place_in_row(*snap_distance_field, distance_x, scaled(47));
    auto const unit_x = snap_distance_field->rect.width + distance_x + scaled(2);
    place_label(*snap_distance_unit_label, unit_x);
    auto const angle_x = unit_x + snap_distance_unit_label->rect.width + scaled(8);
    anchor(*snap_angle_field, angle_x);
    place_in_row(*snap_angle_field, angle_x, scaled(39));
    auto const degree_x = snap_angle_field->rect.width + angle_x + scaled(2);
    place_label(*snap_angle_unit_label, degree_x);
    auto const display_x = engine::gui::unscaled(snap_angle_unit_label->rect.width) + degree_x + scaled(10);
    anchor(*display_button, display_x);
    place_in_row(*display_button, display_x, scaled(60));
    auto const spline_x = scaled(66) + display_x;
    anchor(*spline_view_mode_combo_box, spline_x);
    engine::gui::set_rect(*spline_view_mode_combo_box, {.x = 0, .y = 0, .width = scaled(100), .height = spline_view_mode_combo_box->default_size.height});
    spline_view_mode_combo_box->set_attachment({.left = true, .top = true, .left_margin = spline_x, .top_margin = scaled(1)});
    auto const zoom_x = scaled(106) + spline_x;
    anchor(*reset_view_button, zoom_x);
    place_in_row(*reset_view_button, zoom_x, scaled(70));
    place_label(*field_of_view_label, zoom_x);
    anchor(*field_of_view_slider, zoom_x);
    place_in_row(*field_of_view_slider, scaled(30) + zoom_x, scaled(100));
    anchor(*view_mode_combo_box, zoom_x + 1);
    engine::gui::set_rect(*view_mode_combo_box, {.x = 0, .y = 0, .width = scaled(100), .height = view_mode_combo_box->default_size.height});
    view_mode_combo_box->set_attachment({.right = true, .top = true, .right_margin = scaled(1), .top_margin = scaled(1)});
}

void EditView::update_field_of_view_slider() {
    if (active_view->orthogonal) {
        return;
    }
    field_of_view_slider->set_numeric_value(static_cast<double>(field_of_view));
}

bool EditView::handle_mouse_wheel(engine::gui::WheelMotion const* motion, engine::gui::Point const* anchor) {
    auto const notches = motion->device_delta().y / (engine::gui::WheelMotion::UNITS_PER_NOTCH * engine::gui::scale_factor());
    if (!active_view->orthogonal && cursor_hidden()) {
        auto& movement = view_movement_input();
        auto const saved = movement;
        movement.x = 0;
        movement.y = 0;
        movement.z = notches * -0.02f;
        auto const moved = active_view->move(1.0f, true);
        movement = saved;
        if (moved) {
            update_track_camera();
            invalidate_area(nullptr);
            invalidated = 1;
        }
        return moved;
    }
    if (editor_instance != nullptr && editor_instance->view_mouse_wheel(motion)) {
        return true;
    }
    auto const option_pressed = engine::is_key_pressed(engine::KeyCode::alt);
    auto const zooms = option_pressed != (settings_instance()->mouse_wheel_mode == MouseWheelMode::zoom);
    if (active_view->orthogonal && !zooms) {
        auto const distance = static_cast<engine::gui::ScrollView const*>(scroll_view.get())->wheel_distance(motion->delta);
        pan_orthogonal({.x = -distance.x, .y = distance.y}, true);
        return true;
    }
    if (!zooms) {
        return false;
    }
    if (notches == 0.0f) {
        return true;
    }
    if (!active_view->orthogonal) {
        set_field_of_view(field_of_view - notches);
    } else if (!zoom_orthogonal(std::pow(WHEEL_ZOOM_FACTOR_PER_NOTCH, notches), anchor)) {
        return true;
    }
    invalidate_area(nullptr);
    invalidated = 1;
    update_field_of_view_slider();
    return true;
}

bool EditView::handle_gesture(GestureAction action, float amount, engine::gui::Point const* anchor) {
    switch (action) {
    case GestureAction::zoom_amount:
        if (amount > 0) {
            zoom_in(std::fabs(amount), anchor);
        } else if (amount < 0) {
            zoom_out(std::fabs(amount), anchor);
        } else {
            return true;
        }
        break;
    case GestureAction::zoom_out:
        zoom_out(0.0f, anchor);
        break;
    case GestureAction::zoom_in:
        zoom_in(0.0f, anchor);
        break;
    default:
        return false;
    }
    update_field_of_view_slider();
    return true;
}

bool EditView::handle_mouse_button(engine::MouseButton button, engine::gui::ButtonAction state, engine::gui::Point const* point, engine::KeyModifier const* modifiers) {
    engine::gui::set_focus_view(this, engine::gui::FocusReason::pointer);
    if (button == engine::MouseButton::right && state != engine::gui::ButtonAction::pressed && dragging != 0) {
        dragging = 0;
        if (dragged) {
            dragged = false;
            return true;
        }
    }
    auto const copied_modifiers = static_cast<std::uint8_t>(*modifiers);
    if (editor_instance->view_mouse_button(this, static_cast<std::int32_t>(button), static_cast<std::int32_t>(state), point, &copied_modifiers)) {
        return true;
    }
    if (button != engine::MouseButton::right || state == engine::gui::ButtonAction::released || !active_view->panning_allowed) {
        return true;
    }
    dragging = 1;
    dragged = false;
    engine::gui::Rect visible;
    content_view->visible_rect(&visible);
    drag_anchor = {.x = point->x - visible.x, .y = point->y - visible.y};
    return true;
}

void EditView::invalidate_content() {
    update_track_camera();
    invalidated = 1;
}

void EditView::set_local(bool value, bool updates_check_box) {
    auto const frame = value ? EditHandleFrame::local : EditHandleFrame::global;
    auto const frame_bits = static_cast<std::uint32_t>(EditHandleFrame::global) | static_cast<std::uint32_t>(EditHandleFrame::local);
    variant_mask = (variant_mask & ~frame_bits) | static_cast<std::uint32_t>(frame);
    view_mode.local = value;
    if (updates_check_box) {
        local_check_box->set_boolean_value(value);
    }
}

void EditView::size_changed(engine::gui::Size const*) {
    refresh_layout();
}

void EditView::refresh_layout() {
    if (scroll_view == nullptr || content_view == nullptr || active_view == nullptr) {
        return;
    }
    auto const* scroll = static_cast<engine::gui::ScrollView const*>(scroll_view.get());
    engine::gui::Size const available = {.width = std::max(scroll->page_size.width, 0), .height = std::max(scroll->page_size.height, 0)};
    engine::gui::Size size;
    engine::gui::Point scroll_position;
    active_view->layout(available, size, scroll_position);
    content_view->set_preferred_size(size.width, size.height);
    static_cast<engine::gui::ScrollView*>(scroll_view.get())->scroll_to(&scroll_position);
    navigation_changed();
}

namespace {
constexpr std::size_t NEAR_PLANE_INDEX = 0;

constexpr std::size_t FAR_PLANE_INDEX = 5;
}

bool EditView::build_pick_region(engine::FrustumQuery* region, engine::gui::Point const* point) const {
    engine::Vector3<float> origin;
    engine::Vector3<float> direction;
    if (!pick_ray(static_cast<float>(point->x), static_cast<float>(point->y), origin, direction)) {
        return false;
    }
    auto const half_area = static_cast<std::uint32_t>(settings()->picking_area) >> 1;
    auto const x = point->x;
    auto const y = point->y;
    auto const low_x = static_cast<float>(x - static_cast<std::int32_t>(half_area));
    auto const low_y = static_cast<float>(y - static_cast<std::int32_t>(half_area));
    std::array<engine::Vector3<float>, 4> origins;
    std::array<engine::Vector3<float>, 4> directions;
    if (!pick_ray(low_x, low_y, origins[0], directions[0])) {
        return false;
    }
    auto const next_half_area = static_cast<std::int32_t>(half_area + 1);
    auto const high_x = static_cast<float>(next_half_area + x);
    if (!pick_ray(high_x, low_y, origins[1], directions[1])) {
        return false;
    }
    auto const high_y = static_cast<float>(next_half_area + y);
    if (!pick_ray(low_x, high_y, origins[2], directions[2])) {
        return false;
    }
    if (!pick_ray(high_x, high_y, origins[3], directions[3])) {
        return false;
    }
    region->frustum.reset();
    engine::Plane<float> const far_plane = active_view->view_state.clip_planes.planes[FAR_PLANE_INDEX];
    engine::Plane<float> const near_plane = active_view->view_state.clip_planes.planes[NEAR_PLANE_INDEX];
    auto& corners = region->frustum.corners;
    if (!engine::intersect_ray_with_plane(origins[0], directions[0], near_plane, corners[2], nullptr)) {
        return false;
    }
    if (!engine::intersect_ray_with_plane(origins[1], directions[1], near_plane, corners[3], nullptr)) {
        return false;
    }
    if (!engine::intersect_ray_with_plane(origins[2], directions[2], near_plane, corners[0], nullptr)) {
        return false;
    }
    if (!engine::intersect_ray_with_plane(origins[3], directions[3], near_plane, corners[1], nullptr)) {
        return false;
    }
    if (!engine::intersect_ray_with_plane(origins[0], directions[0], far_plane, corners[6], nullptr)) {
        return false;
    }
    if (!engine::intersect_ray_with_plane(origins[1], directions[1], far_plane, corners[7], nullptr)) {
        return false;
    }
    if (!engine::intersect_ray_with_plane(origins[2], directions[2], far_plane, corners[4], nullptr)) {
        return false;
    }
    if (!engine::intersect_ray_with_plane(origins[3], directions[3], far_plane, corners[5], nullptr)) {
        return false;
    }
    region->frustum.compute_planes();
    region->origin = origin;
    region->direction = direction;
    region->view_state = &active_view->view_state;
    return true;
}

bool EditView::query_pick_region(engine::FrustumQuery* region, engine::gui::Point const* point, bool* object_found) const {
    *object_found = false;
    if (!build_pick_region(region, point)) {
        return false;
    }
    ASSERT(region->view_state != nullptr);
    region->layer_mask = shortcut_mask;
    region->variant_mask = variant_mask;
    auto const& ordered = ordered_object_registry();
    bool any_hit = false;
    for (auto const& object : ordered) {
        if (object->query_frustum(region) != 0) {
            any_hit = true;
            *object_found = true;
        }
    }
    if (any_hit) {
        return true;
    }
    auto hit = engine::scene_octree()->root->query_frustum(region);
    auto const& unordered = unordered_object_registry();
    for (auto const& object : unordered) {
        if (object->query_frustum(region) != 0) {
            hit = true;
        }
    }
    return hit;
}

void EditView::update_track_camera() {
    if (active_view != &track_common_view) {
        return;
    }
    auto* const editor = editor_instance.get();
    if (editor == nullptr) {
        return;
    }
    auto* const track_view = track_common_view.track_view.get();
    auto const coaster = editor->coaster;
    if (coaster == nullptr) {
        return;
    }
    if (coaster->step_point_pos_and_length_update_only == 0) {
        auto& position = track_view->track_position;
        coaster->clamp_position_to_tracks(position);
        coaster->move_position(0.0, position, TrackTrace::center, false, nullptr);
        if (position.track.base_track != nullptr) {
            engine::Matrix4x3rm<double> frame;
            coaster->frame_at(position, false, frame, nullptr, nullptr);
            auto const& ride_view_offset = coaster->style->train_shape.ride_view_offset;
            frame.translate_locally_xy(ride_view_offset.x, ride_view_offset.y);
            engine::Matrix4x3rm<float> view_matrix;
            engine::convert(frame, view_matrix);
            track_view->set_matrix(view_matrix);
        }
    }
}

void EditView::present_offscreen(engine::RendererContext* context, engine::FrameBuffer* target, engine::gui::Point const* position,
                                   engine::gui::Size const* size) {
    if (position->x < 0 || position->y < 0) {
        return;
    }
    if (size->width < 1 || size->height < 1) {
        return;
    }
    auto* const current = offscreen_frame_buffer.get();
    auto const matching = current != nullptr && size->width == current->width && size->height == current->height;
    if (!matching) {
        offscreen_frame_buffer.reset();
        if (size->width >= 1 && size->height >= 1) {
            auto render_buffer = context->renderer->create_render_buffer(engine::PixelFormat::rgba8, true, size, 0);
            if (render_buffer != nullptr) {
                engine::FrameBufferElement const element = {
                    .slot = engine::FrameBufferSlot::color0, .type = engine::FrameBufferElementType::render_buffer, .render_buffer = render_buffer};
                offscreen_frame_buffer = engine::build_frame_buffer(engine::FrameBufferUsage::postfx, 1, &element);
            }
        }
    }
    auto* const frame_buffer = offscreen_frame_buffer.get();
    if (frame_buffer == nullptr) {
        return;
    }
    if (size->width != frame_buffer->width) {
        return;
    }
    if (size->height != frame_buffer->height) {
        return;
    }
    std::array<std::int32_t, 2> const source_position = {position->x, position->y};
    std::array<std::int32_t, 2> const source_size = {size->width, size->height};
    std::array<std::int32_t, 2> const destination_position = {0, 0};
    context->blit(target, frame_buffer, &source_position, &source_size, &destination_position);
}

void EditView::paint(engine::gui::Graphics* graphics) {
    std::uint32_t color = 0xffffffffu;
    engine::gui::find_skin_color(engine::gui::skin(), "background", &color);
    graphics->set_color(color);
    engine::gui::Rect const area = {.x = 0, .y = 0, .width = rect.width, .height = row_height};
    graphics->fill_rect(&area);
}

void EditView::render(engine::gui::GuiRenderer* gui_renderer) {
    if ((flags & static_cast<std::uint32_t>(engine::gui::ViewFlag::visible)) == 0) {
        offscreen_frame_buffer.reset();
    }
    if (offscreen_frame_buffer == nullptr || content_view == nullptr) {
        return;
    }
    engine::gui::Rect rect;
    if (!content_view->visible_rect(&rect)) {
        return;
    }
    engine::gui::Point const origin = {.x = rect.x, .y = rect.y};
    engine::gui::Point screen;
    content_view->view_to_screen(&origin, &screen);
    auto* const frame_buffer = offscreen_frame_buffer.get();
    if (rect.width != frame_buffer->width || rect.height != frame_buffer->height) {
        return;
    }
    engine::gui::Size const size = {.width = rect.width, .height = rect.height};
    gui_renderer->blit_frame_buffer(frame_buffer, 0, 0, &size, &screen);
}
}
