#include "engine/gui/gui_window.hpp"

#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/gui/base_id_object_searcher.hpp"
#include "engine/gui/custom_texture_set.hpp"
#include "engine/gui/default_view_finder.hpp"
#include "engine/gui/find_next_focus_view_iterator.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_console_window.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_object_iterator_callback.hpp"
#include "engine/gui/gui_parameters.hpp"
#include "engine/gui/gui_pointer_state.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_dispatch.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window_draw.hpp"
#include "engine/gui/gui_window_loader.hpp"
#include "engine/gui/label_view.hpp"
#include "engine/gui/prepaint_views_iterator.hpp"
#include "engine/gui/repaint_object_searcher.hpp"
#include "engine/gui/scroll_view.hpp"
#include "engine/gui/shortcut_key_iterator.hpp"
#include "engine/gui/slider_view.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/gui/view_iterator_callback.hpp"
#include "engine/gui/view_searcher.hpp"
#include "engine/gui/views_at_point_iterator.hpp"
#include "engine/gui/window_event_callback.hpp"
#include "engine/gui/window_focus_state.hpp"
#include "engine/gui/window_shadow.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/localization.hpp"
#include "engine/renderer.hpp"
#include "engine/scalar_math.hpp"
#include "engine/string_tools.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::gui {
bool Window::matches_depth(float depth) const {
    return depth == 0.0f || depth == zoom_progress;
}

bool Window::contains_screen_point(Point const& point) const {
    Vector2<double> const screen = {.x = static_cast<double>(point.x), .y = static_cast<double>(point.y)};
    auto const local = screen_to_window(&screen);
    auto const x = static_cast<std::int32_t>(local.x);
    if (x < 0) {
        return false;
    }
    auto const y = static_cast<std::int32_t>(local.y);
    return rect.height > y && y >= 0 && rect.width > x;
}

bool Window::has_style(WindowStyle flag) const {
    return has_flag(style, flag);
}

bool Window::accepts_focus_navigation() const {
    if (!shown || fading_out) {
        return false;
    }
    if (active || has_flag(style, WindowStyle::reachable_under_modal)) {
        return true;
    }
    auto const& windows = GuiState::instance()->windows;
    auto const count = static_cast<std::int32_t>(windows.size());
    std::int32_t index = 0;
    while (index != count && windows[static_cast<std::size_t>(index)].get() != this) {
        ++index;
    }
    if (index == count) {
        return false;
    }
    auto upper = static_cast<std::int64_t>(count);
    for (;;) {
        auto const position = upper - 1;
        auto const* const other = windows[static_cast<std::size_t>(position)].get();
        if (has_flag(other->style, WindowStyle::modal) && other->shown && !other->fading_out) {
            if (index >= upper) {
                return true;
            }
            if (position > index) {
                return false;
            }
        }
        if (position + 1 <= 1) {
            return true;
        }
        upper = position;
    }
}

void Window::send_show_event() {
    if (auto* current = GuiState::instance(); current != nullptr) {
        current->dispatch_window_state_event( EventType::show_window, this);
    }
}

void Window::send_activate_event() {
    if (auto* current = GuiState::instance(); current != nullptr) {
        current->dispatch_window_state_event( EventType::activate_window, this);
    }
}

void Window::send_hide_event() {
    if (auto* current = GuiState::instance(); current != nullptr) {
        current->dispatch_window_state_event( EventType::hide_window, this);
    }
}

void Window::send_close_event() {
    if (auto* current = GuiState::instance(); current != nullptr) {
        current->dispatch_window_state_event( EventType::close_window, this);
    }
}

void Window::show() {
    hide_requested = false;
    send_show_event();
}

bool Window::probe_pointer_target(Point const* point, IntrusivePointer<SystemCursor>* cursor) {
    ViewsAtPointIterator iterator(this, point);
    auto found = false;
    for (;;) {
        Point local;
        auto view = iterator.next(&local);
        if (view.get() == nullptr) {
            break;
        }
        auto const handled = view->mouse_cursor(&local, cursor);
        if (handled) {
            found = true;
            break;
        }
    }
    return found;
}

char const* Window::ResizeView::skin_class_name() const {
    return edge == ResizeEdge::bottom_right ? "windowResizeButton" : "";
}

char const* Window::CloseButtonView::skin_class_name() const {
    return "windowCloseButton";
}

bool Window::CloseButtonView::accepts_focus() {
    return enabled_view_accepts_focus(this);
}

bool Window::MoveView::accepts_focus() {
    return enabled_view_accepts_focus(this);
}

char const* Window::MoveView::skin_class_name() const {
    return !bordered ? "windowMoveButtonBorderless" : "windowMoveButton";
}

namespace {
constexpr float MOVE_VIEW_HEIGHT = 20.0f;
}

Rect Window::MoveView::visible_screen_rect() const {
    auto const base = View::visible_screen_rect();
    auto const unit = scale();
    auto const width = base.width - static_cast<std::int32_t>(unit * 30.0f);
    auto const height = static_cast<std::int32_t>(unit * MOVE_VIEW_HEIGHT);
    return {.x = base.x, .y = base.y, .width = width > 1 ? width : 1, .height = height < base.height ? height : base.height};
}

Point Window::MoveView::visible_screen_end() const {
    auto const rect = visible_screen_rect();
    auto const x = rect.x + rect.width / 2;
    return {.x = x, .y = static_cast<std::int32_t>(scale() * MOVE_VIEW_HEIGHT + static_cast<float>(rect.y))};
}

void Window::MoveView::move_window(Point const* position) {
    auto* const window = this->window;
    if (window == nullptr) {
        return;
    }
    auto const size = Size{.width = window->rect.width, .height = window->rect.height};
    auto const constrained = window->constrained_position(*position, size.width, *screen_size());
    window->set_frame(constrained.x, constrained.y, size.width, size.height);
}

bool Window::MoveView::key_down(KeyCode key, std::int32_t, KeyAction action) {
    if (!has_focus()) {
        return false;
    }
    Vector2<float> direction;
    switch (key) {
    case KeyCode::up:
        direction = {.x = 0.0f, .y = -1.0f};
        break;
    case KeyCode::down:
        direction = {.x = 0.0f, .y = 1.0f};
        break;
    case KeyCode::left:
        direction = {.x = -1.0f, .y = 0.0f};
        break;
    case KeyCode::right:
        direction = {.x = 1.0f, .y = 0.0f};
        break;
    default:
        return false;
    }
    if (action == KeyAction::released) {
        return true;
    }
    auto* const window = this->window;
    if (window == nullptr) {
        return true;
    }
    auto const step = scale() * 10.0f;
    Point const target = {.x = window->rect.x + static_cast<std::int32_t>(direction.x * step),
                          .y = window->rect.y + static_cast<std::int32_t>(direction.y * step)};
    move_window(&target);
    return true;
}

bool Window::MoveView::navigate(NavigationEvent const* event) {
    if (!has_focus()) {
        return false;
    }
    if (event->command != NavigationCommand::stick || !event->stick_active) {
        return false;
    }
    auto* const window = this->window;
    if (window == nullptr) {
        return false;
    }
    auto const squared_magnitude = event->magnitude * event->magnitude;
    auto const unit = scale() * 20.0f;
    auto const delta_x = static_cast<std::int32_t>(unit * (squared_magnitude * event->direction_x));
    auto const delta_y = static_cast<std::int32_t>(unit * (squared_magnitude * -event->direction_y));
    if ((delta_x | delta_y) == 0) {
        return true;
    }
    auto const drag_rect = visible_screen_rect();
    auto const pointer = GuiPointerState::current_position();
    auto const inside = pointer.x >= drag_rect.x && pointer.x < drag_rect.x + drag_rect.width && pointer.y >= drag_rect.y &&
                        pointer.y < drag_rect.y + drag_rect.height;
    auto const previous = Point{.x = window->rect.x, .y = window->rect.y};
    Point const target = {.x = previous.x + delta_x, .y = previous.y + delta_y};
    move_window(&target);
    if (!inside) {
        return true;
    }
    Point const warped = {.x = window->rect.x - previous.x + pointer.x, .y = window->rect.y - previous.y + pointer.y};
    warp_pointer(&warped);
    return true;
}

namespace {
constexpr float FADE_RATE = 1416.6666f;

bool applies_zoom(double zoom) {
    return zoom != 1.0 && std::fabs(zoom) >= 0x1p-22;
}

std::int32_t saturated_integer(double value) {
    return static_cast<std::int32_t>(std::clamp(value, -0x1p31, 0x1p31 - 1.0));
}
}

void Window::mark_repaint() {
    repaint_needed = true;
    if (requests_repaint) {
        request_repaint();
    }
}

void Window::add_animated_view(View* view) {
    if (std::ranges::find(animated_views, view, &IntrusivePointer<View>::get) != animated_views.end()) {
        return;
    }
    animated_views.push_back(IntrusivePointer<View>::retained(view));
    update_animation_timer();
}

void Window::remove_animated_view(View* view) {
    auto const position = std::ranges::find(animated_views, view, &IntrusivePointer<View>::get);
    if (position == animated_views.end()) {
        return;
    }
    animated_views.erase(position);
    update_animation_timer();
}

void Window::invalidate(bool partial, Rect const* area) {
    if (!partial) {
        repaint_needed = true;
    } else if (area == nullptr) {
        auto const full_width = border.left + rect.width + border.right;
        auto const full_height = border.top + rect.height + border.bottom;
        if (full_width <= 0 || full_height <= 0) {
            return;
        }
        repaint_needed = true;
        partial_repaint = true;
        dirty_rects.assign(1, Rect{.x = 0, .y = 0, .width = full_width, .height = full_height});
    } else {
        if (area->width < 1 || area->height < 1) {
            return;
        }
        auto const x = border.left + area->x;
        auto const y = border.top + area->y;
        auto const clamped_x = x > 0 ? x : 0;
        auto const clamped_y = y > 0 ? y : 0;
        auto const clipped_width = (x < 0 ? x : 0) + area->width;
        auto const clipped_height = (y < 0 ? y : 0) + area->height;
        auto const full_width = rect.width + border.left + border.right;
        auto const full_height = rect.height + border.top + border.bottom;
        auto const width = clipped_width + clamped_x > full_width ? full_width - clamped_x : clipped_width;
        auto const height = clipped_height + clamped_y > full_height ? full_height - clamped_y : clipped_height;
        if (width <= 0 || height <= 0) {
            return;
        }
        repaint_needed = true;
        partial_repaint = true;
        dirty_rects.push_back({.x = clamped_x, .y = clamped_y, .width = width, .height = height});
        if (!shown || dirty_rects.size() > 1000) {
            merge_dirty_rects();
        }
    }
    if (requests_repaint) {
        request_repaint();
    }
}

float Window::opacity() const {
    auto result = fade;
    auto const ignores_alpha = has_flag(style, WindowStyle::without_fading);
    if (!ignores_alpha) {
        result = result * (alpha / 255.0f);
    }
    return result;
}

Window* Window::containing_window() const {
    return const_cast<Window*>(this);
}

char const* Window::skin_class_name() const {
    auto const* popup_name = !has_flag(style, WindowStyle::popup_menu) ? "windowNoBorder" : "windowPopupMenu";
    auto const* menu_bar_name = has_flag(style, WindowStyle::menu_bar) ? "windowMenuBar" : popup_name;
    auto const* bordered_name = has_flag(style, WindowStyle::titled) ? "window" : menu_bar_name;
    return has_flag(style, WindowStyle::tooltip) ? "windowTooltip" : bordered_name;
}

void Window::view_rect_in_window(View const* view, Rect* result) const {
    Point position;
    if (view != nullptr) {
        position = {.x = view->rect.x, .y = view->rect.y};
        for (auto const* parent = view->parent_view; parent != nullptr; parent = parent->parent_view) {
            position.x = parent->insets.left + position.x + parent->child_origin.x;
            position.y = parent->insets.top + position.y + parent->child_origin.y;
            position.x = parent->rect.x + position.x;
            position.y = parent->rect.y + position.y;
        }
    }
    result->x = position.x;
    result->y = position.y;
    result->width = view->rect.width;
    result->height = view->rect.height;
}

void Window::view_to_screen(View const* view, Point const* point, Point* result) const {
    auto x = point->x;
    auto y = point->y;
    if (view != nullptr) {
        x = view->rect.x + x;
        y = view->rect.y + y;
        for (auto const* parent = view->parent_view; parent != nullptr; parent = parent->parent_view) {
            x = parent->insets.left + x + parent->child_origin.x;
            y = parent->insets.top + y + parent->child_origin.y;
            x = parent->rect.x + x;
            y = parent->rect.y + y;
        }
    }
    auto const origin_x = static_cast<double>(rect.x);
    auto const origin_y = static_cast<double>(rect.y);
    auto screen_x = static_cast<double>(x) + origin_x;
    auto screen_y = static_cast<double>(y) + origin_y;
    if (applies_zoom(zoom)) {
        auto const center_x = 0.5 * static_cast<double>(rect.width) + origin_x;
        auto const center_y = 0.5 * static_cast<double>(rect.height) + origin_y;
        screen_x = (screen_x - center_x) * zoom + center_x;
        screen_y = (screen_y - center_y) * zoom + center_y;
    }
    result->x = static_cast<std::int32_t>(static_cast<std::int64_t>(screen_x));
    result->y = static_cast<std::int32_t>(static_cast<std::int64_t>(screen_y));
}

Point Window::view_to_window(View const* view, Point point) const {
    if (view == nullptr) {
        return point;
    }
    point.x = view->rect.x + point.x;
    point.y = view->rect.y + point.y;
    for (auto const* parent = view->parent_view; parent != nullptr; parent = parent->parent_view) {
        point.x = parent->rect.x + (parent->insets.left + (parent->child_origin.x + point.x));
        point.y = parent->rect.y + (parent->insets.top + (parent->child_origin.y + point.y));
    }
    return point;
}

Point Window::window_to_view(View const* view, Point point) const {
    if (view == nullptr) {
        return point;
    }
    point.x = point.x - view->rect.x;
    point.y = point.y - view->rect.y;
    for (auto const* parent = view->parent_view; parent != nullptr; parent = parent->parent_view) {
        point.x = point.x - (parent->insets.left + (parent->child_origin.x + parent->rect.x));
        point.y = point.y - (parent->insets.top + (parent->child_origin.y + parent->rect.y));
    }
    return point;
}

Vector2<double> Window::screen_to_window(Vector2<double> const* point) const {
    auto const origin_x = static_cast<double>(rect.x);
    auto const origin_y = static_cast<double>(rect.y);
    if (!applies_zoom(zoom)) {
        return {.x = point->x - origin_x, .y = point->y - origin_y};
    }
    auto const center_x = static_cast<double>(rect.width) * 0.5 + origin_x;
    auto const center_y = static_cast<double>(rect.height) * 0.5 + origin_y;
    auto const unzoomed_x = center_x + (point->x - center_x) / zoom;
    auto const unzoomed_y = center_y + (point->y - center_y) / zoom;
    return {.x = unzoomed_x - origin_x, .y = unzoomed_y - origin_y};
}

void Window::screen_to_view(View const* view, Point const* point, Point* result) const {
    Vector2<double> const screen{.x = static_cast<double>(point->x), .y = static_cast<double>(point->y)};
    auto const local = screen_to_window(&screen);
    auto x = saturated_integer(local.x);
    auto y = saturated_integer(local.y);
    if (view != nullptr) {
        x = x - view->rect.x;
        y = y - view->rect.y;
        for (auto const* parent = view->parent_view; parent != nullptr; parent = parent->parent_view) {
            auto const offset_x = parent->insets.left + parent->child_origin.x;
            auto const offset_y = parent->insets.top + parent->child_origin.y;
            x = x - parent->rect.x - offset_x;
            y = y - parent->rect.y - offset_y;
        }
    }
    result->x = x;
    result->y = y;
}

IntrusivePointer<View> Window::find_view_at(std::int32_t maximum_depth, std::int32_t* depth, View* view, std::int32_t* x, std::int32_t* y) const {
    auto const point_x = *x;
    auto const point_y = *y;
    IntrusivePointer<View> result;
    if (maximum_depth != -1 && *depth >= maximum_depth) {
        return result;
    }
    if ((view->flags & static_cast<std::uint32_t>(ViewFlag::visible)) == 0) {
        return result;
    }
    if (point_x < 0 || point_x >= view->rect.width || point_y < 0 || point_y >= view->rect.height) {
        return result;
    }
    result = IntrusivePointer<View>::retained(view);
    *depth = *depth + 1;
    auto const left = view->insets.left;
    if (point_x < left || point_x >= view->rect.width - view->insets.right) {
        return result;
    }
    auto const top = view->insets.top;
    if (point_y < top || point_y >= view->rect.height - view->insets.bottom) {
        return result;
    }
    auto const count = static_cast<std::int32_t>(view->child_views.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto const child = view->child_view_at(index);
        std::int32_t local_x = point_x - view->child_origin.x - (child->rect.x + left);
        std::int32_t local_y = point_y - view->child_origin.y - (child->rect.y + top);
        auto const found = find_view_at(maximum_depth, depth, child.get(), &local_x, &local_y);
        if (found.get() == nullptr) {
            continue;
        }
        if (found.get() != result.get()) {
            result = IntrusivePointer<View>::retained(found.get());
        }
        *x = local_x;
        *y = local_y;
    }
    return result;
}

IntrusivePointer<View> Window::find_view_at_screen(std::int32_t maximum_depth, std::int32_t* depth, Point const* point, std::int32_t* x,
                                               std::int32_t* y) const {
    Point local;
    screen_to_view(nullptr, point, &local);
    *depth = 0;
    auto result = find_view_at(maximum_depth, depth, root_view.get(), &local.x, &local.y);
    if (result.get() != nullptr) {
        *x = local.x;
        *y = local.y;
    }
    return result;
}

IntrusivePointer<GUIObject> Window::find_object(char const* identifier) const {
    BaseIdObjectSearcher searcher(identifier);
    root_view->broadcast(&searcher);
    return IntrusivePointer<GUIObject>::retained(searcher.found_object.get());
}

IntrusivePointer<View> Window::find_view(char const* identifier) const {
    ViewSearcher searcher(identifier);
    root_view->iterate(&searcher);
    return IntrusivePointer<View>::retained(searcher.found_view.get());
}

void Window::update_zoom_animation(float delta) {
    if (!shown) {
        return;
    }
    auto current = zoom_progress;
    auto const target = zoom_target;
    if (!(current == target)) {
        if (current == 0.0f) {
            current = -1.3f;
        }
        if (current < target) {
            current = current + delta;
            zoom_progress = current;
            if (current > target) {
                zoom_progress = target;
                current = target;
            }
        } else {
            current = current - delta;
            zoom_progress = current;
            if (current < target) {
                zoom_progress = target;
                current = target;
            }
        }
    }
    if (!zoom_enabled) {
        return;
    }
    if (!(std::fabs(current) >= 0x1p-22f)) {
        zoom = 1.0;
        return;
    }
    auto const factor = static_cast<double>(std::fabs(-1.1f / current));
    zoom = factor * factor;
}

bool Window::is_animating() const {
    if (!shown) {
        return false;
    }
    if (!has_flag(style, WindowStyle::without_fading) && (fading_out || fading_in)) {
        return true;
    }
    if (fires_update_events) {
        return true;
    }
    return !animated_views.empty();
}

void Window::set_listener(CustomTextureSet* listener) {
    if (custom_texture_set.get() == listener) {
        return;
    }
    custom_texture_set = IntrusivePointer<CustomTextureSet>::retained(listener);
}

bool Window::update_fade(float delta) {
    if (has_flag(style, WindowStyle::without_fading)) {
        return false;
    }
    if (fading_out) {
        auto const faded = delta * -FADE_RATE + alpha;
        alpha = faded;
        if (faded <= 0.0f) {
            alpha = 0.0f;
            fading_out = false;
            shown = false;
            update_animation_timer();
            send_close_event();
            return true;
        }
        mark_repaint();
        return false;
    }
    if (!fading_in) {
        return false;
    }
    auto const target = !active ? 240.0f : 255.0f;
    auto const step = delta * FADE_RATE;
    auto const current = alpha;
    if (current < target) {
        auto const raised = step + current;
        alpha = raised;
        if (raised >= target) {
            fading_in = false;
            alpha = target;
            update_animation_timer();
        }
        mark_repaint();
        return false;
    }
    if (current > target) {
        auto const lowered = current - step;
        alpha = lowered;
        if (lowered <= target) {
            fading_in = false;
            alpha = target;
            update_animation_timer();
        }
        mark_repaint();
        return false;
    }
    fading_in = false;
    update_animation_timer();
    return false;
}

void Window::update_animated_views(std::int32_t time, float delta) {
    if (animated_views.empty()) {
        return;
    }
    updating_views = animated_views;
    for (auto const& view : updating_views) {
        if (std::ranges::find(animated_views, view) == animated_views.end()) {
            continue;
        }
        view->update(time, delta);
    }
    updating_views.clear();
}

void Window::update(std::int32_t time, float delta) {
    if (updating) {
        return;
    }
    updating = true;
    if (shown && !update_fade(delta)) {
        update_animated_views(time, delta);
        if (fires_update_events) {
            Variant first;
            Variant second;
            fire_event(WindowEvent::update, time, first, second);
        }
    }
    updating = false;
}

namespace {
constexpr auto layer_styles = WindowStyle::base_window | WindowStyle::topmost;

constexpr Attachment UNTITLED_MOVE_ATTACHMENT = {
    .left = true,
    .right = true,
    .top = true,
    .bottom = true,
    .left_margin = 1,
    .right_margin = 1,
    .top_margin = 1,
    .bottom_margin = 1,
};
}

View* Window::create_resize_view(ResizeEdge edge, bool corner) {
    return new ResizeView(edge, corner);
}

void Window::install_frame_view(IntrusivePointer<View>& slot, View* view) {
    slot.reset(view);
    slot->set_enabled(false);
    slot->set_visible(false);
    auto const added = slot;
    root_view->add_child_view(&added);
}

Window::ResizeView::ResizeView(ResizeEdge resize_edge, bool resize_corner) {
    edge = resize_edge;
    corner = resize_corner;
    flags &= ~static_cast<std::uint32_t>(ViewFlag::focusable);
    apply_current_skin();
}

Window::MoveView::MoveView() {
    flags &= ~static_cast<std::uint32_t>(ViewFlag::focusable);
    apply_current_skin();
}

Window::CloseButtonView::CloseButtonView() {
    flags &= ~static_cast<std::uint32_t>(ViewFlag::focusable);
    apply_current_skin();
    flags |= static_cast<std::uint32_t>(ViewFlag::close_button);
}

void Window::set_frame_view_state(View* view, bool enabled) {
    view->set_enabled(enabled);
    view->set_visible(enabled);
}

void Window::set_event_callback(RefObject* const* callback) {
    if (event_callback.get() == *callback) {
        return;
    }
    event_callback = IntrusivePointer<RefObject>::retained(*callback);
}

void Window::register_window() {
    auto* state = GuiState::instance();
    if (state == nullptr) {
        return;
    }
    state->registered_windows.push_back(this);
}

void Window::update_move_view() {
    auto* view = move_view.get();
    if (view == nullptr) {
        return;
    }
    auto const current = style;
    auto const movable = has_flag(current, WindowStyle::movable);
    set_frame_view_state(view, movable);
    if (!movable) {
        return;
    }
    auto* move = static_cast<MoveView*>(move_view.get());
    if (!has_flag(style, WindowStyle::titled)) {
        move->bordered = false;
        Attachment attachment = UNTITLED_MOVE_ATTACHMENT;
        move_view->set_attachment(attachment);
        return;
    }
    move->bordered = true;
    auto* current_skin = skin();
    auto* window_style = skin_style();
    if (current_skin == nullptr || window_style == nullptr) {
        return;
    }
    Attachment attachment;
    Rect button{};
    window_style->find_rect("moveButtonRect", &button, true);
    attachment.top = true;
    attachment.left = true;
    attachment.right = true;
    attachment.left_margin = button.x;
    attachment.right_margin = button.width;
    attachment.top_margin = button.y;
    auto* moved = move_view.get();
    Rect const area = {.x = moved->rect.x, .y = moved->rect.y, .width = moved->rect.width, .height = button.height};
    moved->set_rect(&area);
    move_view->set_attachment(attachment);
}

void Window::set_style(WindowStyle* requested_style) {
    auto adjusted = *requested_style;
    auto const sizing = adjusted & layer_styles;
    if (sizing == layer_styles) {
        adjusted &= ~WindowStyle::base_window;
    }
    auto const tooltip = adjusted & WindowStyle::tooltip;
    if (tooltip != WindowStyle{}) {
        adjusted &= ~WindowStyle::titled;
    }
    auto const titled = adjusted & WindowStyle::titled;
    if (titled != WindowStyle{}) {
        adjusted &= ~WindowStyle::skinless;
    }
    if (sizing == layer_styles || (tooltip | titled) != WindowStyle{}) {
        *requested_style = adjusted;
    }
    if (adjusted == style) {
        return;
    }
    style = adjusted;
    for (auto const index : {0, 2, 1, 6, 3, 7, 5, 4}) {
        set_frame_view_state(resize_views[static_cast<std::size_t>(index)].get(), has_flag(style, WindowStyle::resizable));
    }
    set_frame_view_state(close_button_view.get(), has_flag(style, WindowStyle::closable));
    update_move_view();
    apply_current_skin();
}

Window::Window(WindowStyle const* requested_style) {
    root_view.reset(new View());
    root_view->set_window(this);
    install_frame_view(move_view, new MoveView());
    content_view.reset(new View());
    content_view->set_content_flag(true);
    {
        auto const added = content_view;
        root_view->add_child_view(&added);
    }
    install_frame_view(resize_views[2], create_resize_view(ResizeEdge::bottom_left, false));
    install_frame_view(resize_views[1], create_resize_view(ResizeEdge::bottom, false));
    install_frame_view(resize_views[6], create_resize_view(ResizeEdge::left, false));
    install_frame_view(resize_views[7], create_resize_view(ResizeEdge::top, false));
    install_frame_view(resize_views[5], create_resize_view(ResizeEdge::top_left, false));
    install_frame_view(resize_views[4], create_resize_view(ResizeEdge::top_right, false));
    install_frame_view(resize_views[3], create_resize_view(ResizeEdge::right, false));
    install_frame_view(resize_views[0], create_resize_view(ResizeEdge::bottom_right, true));
    install_frame_view(close_button_view, new CloseButtonView());
    if (has_flag(*requested_style, WindowStyle::translucent | WindowStyle::popup_menu | WindowStyle::menu_bar)) {
        fade = 0.95f;
    }
    minimum_size = {};
    frame_insets = {};
    visible_insets = {};
    border = {};
    shadow_size = 0;
    shadow_offset = {};
    background_color = 0xffffffff;
    if (!has_flag(*requested_style, WindowStyle::without_focus_state)) {
        focus_state = std::make_unique<WindowFocusState>();
    }
    auto copied = *requested_style;
    set_style(&copied);
    register_window();
    apply_current_skin();
}

void Window::unregister_window() {
    auto* state = GuiState::instance();
    if (state == nullptr) {
        return;
    }
    auto& windows = state->registered_windows;
    if (auto const found = std::find(windows.begin(), windows.end(), this); found != windows.end()) {
        windows.erase(found);
    }
}

Window::~Window() {
    unregister_window();
    for (auto* slot : {&resize_views[0], &resize_views[2], &resize_views[1], &resize_views[6], &resize_views[3], &resize_views[7],
                       &resize_views[5], &resize_views[4], &move_view, &close_button_view}) {
        if (*slot == nullptr) {
            continue;
        }
        if (root_view != nullptr) {
            root_view->remove_child_view(slot->get());
        }
        slot->reset();
    }
    if (auto* captured = mouse_capture_view(); captured != nullptr && captured->window == this) {
        auto const held_capture = IntrusivePointer<View>::retained(captured);
        set_mouse_capture_view(nullptr);
        captured->set_window(nullptr);
    }
    for (auto* slot : {&default_button_view, &default_view_reference}) {
        if (*slot == nullptr) {
            continue;
        }
        if ((*slot)->window == this) {
            (*slot)->set_window(nullptr);
        }
        slot->reset();
    }
    content_view.reset();
    root_view->set_window(nullptr);
    {
        auto focused = retained_focus_view();
        if (focused.get() != nullptr && focused->window == this) {
            focused->set_window(nullptr);
            set_focus_view(nullptr, FocusReason::pointer);
        }
        root_view.reset();
    }
    animated_views.clear();
}

namespace {
constexpr std::int32_t MAXIMUM_SPLIT_PIECES = 4;

constexpr std::int32_t SHADOW_SIZE_PADDING = 3;

constexpr double HALF = 0.5;
}

bool Window::split_first_validated_overlap() {
    for (auto& dirty : dirty_rects) {
        for (auto const& validated : validated_rects) {
            if (!dirty.intersects(validated)) {
                continue;
            }
            std::array<Rect, MAXIMUM_SPLIT_PIECES> pieces;
            auto const piece_count = dirty.subtract(validated, pieces.data());
            dirty = dirty_rects.back();
            dirty_rects.pop_back();
            dirty_rects.insert(dirty_rects.end(), pieces.begin(), pieces.begin() + piece_count);
            return true;
        }
    }
    return false;
}

bool Window::merge_adjacent_rects(std::vector<Rect>* rects) {
    auto merged = false;
    while (rects->size() >= 2) {
        auto changed = false;
        for (auto index = rects->size() - 1; index > 0; --index) {
            auto* const current = rects->data() + index;
            for (auto other_index = index; other_index-- > 0;) {
                if ((*rects)[other_index].merge_adjacent(*current)) {
                    rects->erase(rects->begin() + static_cast<std::ptrdiff_t>(index));
                    merged = true;
                    changed = true;
                    break;
                }
            }
        }
        if (!changed) {
            break;
        }
    }
    return merged;
}

bool Window::remove_contained_rects(std::vector<Rect>* rects) {
    auto removed = false;
    while (rects->size() >= 2) {
        auto changed = false;
        for (auto index = rects->size() - 1; index > 0; --index) {
            auto* const current = rects->data() + index;
            for (auto other_index = index; other_index-- > 0;) {
                auto* const other = rects->data() + other_index;
                if (current->is_inside(*other)) {
                    rects->erase(rects->begin() + static_cast<std::ptrdiff_t>(index));
                    removed = true;
                    changed = true;
                    break;
                }
                if (other->is_inside(*current)) {
                    *other = *current;
                    rects->erase(rects->begin() + static_cast<std::ptrdiff_t>(index));
                    removed = true;
                    changed = true;
                    break;
                }
            }
        }
        if (!changed) {
            break;
        }
    }
    return removed;
}

bool Window::split_overlapping_rects(std::vector<Rect>* rects) {
    auto const split_first_overlap = [](std::vector<Rect>* rects_to_split) {
        auto const count = rects_to_split->size();
        for (std::size_t index = 0; index != count; ++index) {
            for (std::size_t other_index = 0; other_index != count; ++other_index) {
                if (index == other_index) {
                    continue;
                }
                auto* const current = rects_to_split->data() + index;
                auto const* const other = rects_to_split->data() + other_index;
                if (!current->intersects(*other)) {
                    continue;
                }
                std::array<Rect, MAXIMUM_SPLIT_PIECES> pieces;
                auto const piece_count = current->subtract(*other, pieces.data());
                rects_to_split->erase(rects_to_split->begin() + static_cast<std::ptrdiff_t>(index));
                rects_to_split->insert(rects_to_split->end(), pieces.begin(), pieces.begin() + piece_count);
                return true;
            }
        }
        return false;
    };
    auto split = false;
    while (!rects->empty() && split_first_overlap(rects)) {
        split = true;
    }
    return split;
}

void Window::merge_dirty_rects(std::vector<Rect>* rects) {
    for (;;) {
        auto repeat = merge_adjacent_rects(rects);
        if (remove_contained_rects(rects)) {
            repeat = true;
        }
        if (split_overlapping_rects(rects)) {
            repeat = true;
        }
        if (!repeat) {
            return;
        }
    }
}

void Window::draw_background(Graphics* graphics) {
    auto const previous_color = graphics->current_color();
    graphics->set_color(background_color);
    Rect const area = {.x = content_rect.x - rect.x, .y = content_rect.y - rect.y, .width = content_rect.width, .height = content_rect.height};
    graphics->fill_rect(&area);
    graphics->set_color(previous_color);
}

void Window::merge_dirty_rects() {
    merge_dirty_rects(&dirty_rects);
}

void Window::remove_validated_rects() {
    while (!dirty_rects.empty() && !validated_rects.empty()) {
        if (!split_first_validated_overlap()) {
            return;
        }
    }
}

void Window::add_validated_rect(Rect const* area) {
    auto& added = validated_rects.emplace_back(*area);
    added.x += border.left;
    added.y += border.top;
}

void Window::paint_view(Graphics* graphics, View* view, std::vector<Rect> const* rects) {
    if ((view->flags & static_cast<std::uint32_t>(ViewFlag::visible)) == 0) {
        return;
    }
    Rect clip;
    graphics->clip_rect(&clip);
    if (clip.width < 1 || clip.height < 1) {
        return;
    }
    graphics->push_clip(&view->rect, false);
    graphics->clip_rect(&clip);
    if (clip.width >= 1 && clip.height >= 1) {
        Point const origin = {.x = view->rect.x, .y = view->rect.y};
        graphics->push_translation(&origin);
        auto visible = true;
        if (!rects->empty()) {
            auto position = origin;
            for (auto const* parent = view->parent_view; parent != nullptr; parent = parent->parent_view) {
                position = {.x = parent->insets.left + position.x, .y = parent->insets.top + position.y};
                position = {.x = position.x + parent->child_origin.x, .y = position.y + parent->child_origin.y};
                position = {.x = position.x + parent->rect.x, .y = position.y + parent->rect.y};
            }
            Rect const area = {.x = border.left + position.x, .y = border.top + position.y, .width = view->rect.width, .height = view->rect.height};
            visible = std::any_of(rects->begin(), rects->end(), [&](Rect const& dirty) { return area.intersects(dirty); });
        }
        if (visible) {
            graphics->reset_state();
            view->paint(graphics);
            auto const count = static_cast<std::int32_t>(view->child_views.size());
            if (count >= 1) {
                auto const insets = view->insets;
                auto const inset = insets.left > 0 || insets.top > 0 || insets.right > 0 || insets.bottom > 0;
                if (inset) {
                    Rect const inner = {.x = insets.left,
                                        .y = insets.top,
                                        .width = view->rect.width - (insets.right + insets.left),
                                        .height = view->rect.height - (insets.bottom + insets.top)};
                    graphics->push_clip(&inner, false);
                    graphics->clip_rect(&clip);
                }
                if (clip.width >= 1 && clip.height >= 1) {
                    auto const left = view->insets.left;
                    auto const top = view->insets.top;
                    auto const offset = view->child_origin;
                    auto const translated = left >= 1 || top >= 1 || offset.x != 0 || offset.y != 0;
                    if (translated) {
                        Point const child_offset = {.x = offset.x + left, .y = offset.y + top};
                        graphics->push_translation(&child_offset);
                    }
                    for (std::int32_t index = 0; index != count; ++index) {
                        auto const child = view->child_view_at(index);
                        paint_view(graphics, child.get(), rects);
                    }
                    if (translated) {
                        graphics->pop_translation();
                    }
                }
                if (inset) {
                    graphics->pop_clip();
                }
            }
        }
        graphics->pop_translation();
    }
    graphics->pop_clip();
}

void Window::draw(GuiRenderer* gui_renderer, Graphics* graphics) {
    if (has_flag(style, WindowStyle::without_focus_state)) {
        if (custom_texture_set == nullptr) {
            return;
        }
        graphics->set_color(0xffffffff);
        auto x = static_cast<double>(rect.x);
        auto y = static_cast<double>(rect.y);
        auto const scale = zoom;
        auto const width = static_cast<double>(rect.width);
        auto const height = static_cast<double>(rect.height);
        if (is_zoomed()) {
            auto const center_x = width * HALF + x;
            auto const center_y = height * HALF + y;
            x = (x - center_x) * scale + center_x;
            y = (y - center_y) * scale + center_y;
        }
        Vector3<float> const position = {.x = static_cast<float>(x), .y = static_cast<float>(y), .z = zoom_progress};
        gui_renderer->draw_custom_texture_set(custom_texture_set.get(), &position, graphics->effective_alpha, static_cast<float>(scale * width),
                                              static_cast<float>(scale * height));
        return;
    }
    auto const content_size = Size{.width = rect.width, .height = rect.height};
    auto const frame = border;
    std::vector<Rect> rects;
    PrepaintViewsIterator iterator;
    root_view->iterate(&iterator);
    if (!validated_rects.empty()) {
        merge_dirty_rects(&validated_rects);
        remove_validated_rects();
        validated_rects.clear();
    }
    merge_dirty_rects(&dirty_rects);
    auto const drawable_width = frame.left + content_size.width + frame.right;
    auto const drawable_height = frame.top + content_size.height + frame.bottom;
    rects = std::move(dirty_rects);
    dirty_rects.clear();
    auto const has_rects = !rects.empty();
    std::uint32_t* pixels = nullptr;
    auto const rebuild_tiles = [&] {
        focus_state->rebuild(pixels, drawable_width, drawable_height, !has_flag(style, WindowStyle::without_alpha_channel), gui_renderer->head_mounted_view);
        resized = false;
    };
    if (partial_repaint) {
        partial_repaint = false;
        pixels = graphics->allocate_pixels(drawable_width, drawable_height);
        WindowShadow* shadow = nullptr;
        auto const minimum_shadow_extent = shadow_size << 2 | SHADOW_SIZE_PADDING;
        if (!has_flag(style, WindowStyle::without_shadow) && shadow_size != 0 && drawable_width >= minimum_shadow_extent &&
            drawable_height >= minimum_shadow_extent) {
            auto const* const class_name = skin_class_name();
            auto& shadows = GuiState::instance()->window_shadows;
            for (auto const& candidate : shadows) {
                if (candidate->skin_class_name == class_name && candidate->radius == shadow_size && candidate->offset_x == shadow_offset.x &&
                    candidate->offset_y == shadow_offset.y) {
                    shadow = candidate.get();
                    break;
                }
            }
            if (shadow == nullptr) {
                shadow = shadows.emplace_back(std::make_unique<WindowShadow>(class_name, shadow_size, shadow_offset.x, shadow_offset.y)).get();
            }
        }
        auto const shadow_generating = shadow != nullptr && !shadow->rendered;
        auto const passes = shadow_generating ? 2 : 1;
        Rect union_rect;
        if (has_rects) {
            union_rect = rects.front();
            for (auto const& dirty : std::span{rects}.subspan(1)) {
                union_rect = union_rect.united(dirty);
            }
        }
        auto const push_union_clip = [&] {
            if (has_rects) {
                graphics->push_clip(&union_rect, false);
            }
        };
        auto const draw_generated_shadow = [&] {
            if (shadow != nullptr && shadow->rendered) {
                push_union_clip();
                shadow->draw_frame(graphics, drawable_width, drawable_height);
                if (has_rects) {
                    graphics->pop_clip();
                    graphics->push_clip(&union_rect, false);
                }
                return;
            }
            push_union_clip();
        };
        auto const paint_pass = [&] {
            if (shadow == nullptr && (border.top != 0 || border.left != 0 || border.bottom != 0 || border.right != 0)) {
                graphics->set_color(0);
                Rect const area = {.x = 0, .y = 0, .width = drawable_width, .height = drawable_height};
                graphics->fill_rect(&area);
            }
            Point const border_origin = {.x = border.left, .y = border.top};
            graphics->push_translation(&border_origin);
            if (has_flag(style, WindowStyle::tooltip | WindowStyle::titled)) {
                draw_skin(graphics, nullptr);
            } else if (has_flag(style, WindowStyle::custom_background)) {
                draw_background(graphics);
            } else if (!has_flag(style, WindowStyle::skinless)) {
                draw_skin(graphics, nullptr);
            }
            Rect const content = {.x = 0, .y = 0, .width = rect.width, .height = rect.height};
            graphics->push_clip(&content, false);
            paint_view(graphics, root_view.get(), &rects);
            graphics->pop_clip();
            graphics->pop_translation();
            if (has_rects) {
                graphics->pop_clip();
            }
        };
        if (shadow_generating) {
            shadow->clear_frame(graphics, drawable_width, drawable_height);
            push_union_clip();
        } else {
            draw_generated_shadow();
        }
        paint_pass();
        if (shadow_generating) {
            shadow->render(graphics, drawable_width, drawable_height);
        }
        for (auto remaining = passes - 1; remaining != 0; --remaining) {
            graphics->reset_state();
            draw_generated_shadow();
            paint_pass();
        }
        if (resized) {
            rebuild_tiles();
        } else if (drawable_width >= 1 && drawable_height >= 1) {
            ASSERT(drawable_width == focus_state->width);
            ASSERT(drawable_height == focus_state->height);
            for (auto const& dirty : rects) {
                focus_state->update(pixels, dirty.x, dirty.y, dirty.width, dirty.height);
            }
        }
    } else if (resized) {
        rebuild_tiles();
    }
    if (pixels != nullptr) {
        graphics->release_pixels();
    }
    if (drawable_width >= 1 && drawable_height >= 1) {
        graphics->set_color(0xffffffff);
        auto x = static_cast<double>(-border.left) + static_cast<double>(rect.x);
        auto y = static_cast<double>(-border.top) + static_cast<double>(rect.y);
        auto const scale = zoom;
        if (is_zoomed()) {
            auto const center_x = static_cast<double>(rect.width) * HALF + static_cast<double>(rect.x);
            auto const center_y = static_cast<double>(rect.height) * HALF + static_cast<double>(rect.y);
            x = (x - center_x) * scale + center_x;
            y = (y - center_y) * scale + center_y;
        }
        Vector3<float> const position = {.x = static_cast<float>(x), .y = static_cast<float>(y), .z = zoom_progress};
        gui_renderer->draw_tile_bitmap(focus_state.get(), &position, !has_flag(style, WindowStyle::without_alpha_channel), graphics->effective_alpha, static_cast<float>(scale));
        if (root_view != nullptr) {
            root_view->render_recursively(gui_renderer);
        }
    }
    repaint_needed = false;
}

void Window::set_view_visible(char const* name, bool visible) {
    ViewSearcher searcher(name);
    root_view->iterate(&searcher);
    auto const view = searcher.found_view;
    if (view == nullptr) {
        return;
    }
    view->set_visible(visible);
}

void Window::set_view_focus(char const* name, bool focused) {
    ViewSearcher searcher(name);
    root_view->iterate(&searcher);
    auto const view = searcher.found_view;
    if (view == nullptr) {
        return;
    }
    view->set_focused(focused);
}

void Window::set_view_enabled(char const* name, bool enabled) {
    ViewSearcher searcher(name);
    root_view->iterate(&searcher);
    auto const view = searcher.found_view;
    if (view == nullptr) {
        return;
    }
    view->set_enabled(enabled);
}

void Window::set_enabled_for_all(bool enabled, std::initializer_list<char const*> names) {
    set_enabled_for_all(enabled, std::span(names.begin(), names.size()));
}

void Window::set_enabled_for_all(bool enabled, std::span<char const* const> names) {
    for (auto const* name : names) {
        set_view_enabled(name, enabled);
    }
}

bool Window::is_view_enabled(char const* name) const {
    ViewSearcher searcher(name);
    root_view->iterate(&searcher);
    auto const view = searcher.found_view;
    if (view == nullptr) {
        return false;
    }
    return view->is_enabled();
}

bool Window::get_view_float(char const* name, float* value) const {
    auto numeric = static_cast<double>(*value);
    auto const found = get_view_numeric(name, &numeric);
    *value = static_cast<float>(numeric);
    return found;
}

namespace {
bool closable(Window const* window) {
    return window != nullptr && window->shown && !window->fading_out;
}

void close_window(Window* window) {
    Variant const first{};
    Variant const second{};
    if (window->fire_event(WindowEvent::close_requested, 0, first, second)) {
        return;
    }
    if (!window->shown || window->fading_out) {
        return;
    }
    window->hide();
}
}

bool Window::activate_view(char const* identifier) const {
    auto const view = find_view(identifier);
    if (view.get() == nullptr) {
        return false;
    }
    return view->activate();
}

void Window::hide() {
    hide_requested = true;
    send_hide_event();
}

bool Window::key_down(KeyCode key, std::int32_t scan_code, KeyAction action) {
    if (has_flag(style, WindowStyle::tooltip)) {
        return false;
    }
    if (action == KeyAction::pressed) {
        ShortcutKeyIterator shortcuts;
        root_view->broadcast(&shortcuts);
        if (shortcuts.handled) {
            return true;
        }
    }
    auto const position = GuiPointerState::current_position();
    ViewsAtPointIterator iterator(this, &position);
    while (true) {
        Point local;
        auto const view = iterator.next(&local);
        if (view.get() == nullptr) {
            break;
        }
        if (view->key_down(key, scan_code, action)) {
            return true;
        }
    }
    Variant const first = scan_code;
    Variant const second = static_cast<std::int32_t>(action);
    auto const handled = fire_event(WindowEvent::key, static_cast<std::int32_t>(key), first, second);
    if (action != KeyAction::pressed || handled) {
        return handled;
    }
    if (key == KeyCode::enter || key == KeyCode::return_key) {
        if (!has_flag(style, WindowStyle::modal)) {
            return false;
        }
        refresh_after_focus_change();
        auto const default_view = default_view_reference;
        if (default_view.get() == nullptr) {
            return false;
        }
        return default_view->activate();
    }
    if (key != KeyCode::escape) {
        return false;
    }
    return activate_view("gui.cancel") || activate_view("gui.okclose");
}

bool Window::CloseButtonView::mouse_moved(Point const*) {
    return true;
}

bool Window::CloseButtonView::mouse_button(MouseButton button, bool state, Point const*, KeyModifier const*) {
    if (button == MouseButton::left && state && closable(window) && !window->hide_requested) {
        close_window(window);
    }
    return true;
}

bool Window::CloseButtonView::key_down(KeyCode key, std::int32_t, KeyAction action) {
    if (!has_focus()) {
        return false;
    }
    if (key != KeyCode::enter && key != KeyCode::return_key && key != KeyCode::space) {
        return false;
    }
    if (action == KeyAction::pressed && closable(window) && !window->hide_requested) {
        close_window(window);
    }
    return true;
}

bool Window::CloseButtonView::navigate(NavigationEvent const* event) {
    auto const select = has_focus() && event->command == NavigationCommand::select;
    if (select && event->pressed == NavigationPressState::pressed && closable(window) && !window->hide_requested) {
        close_window(window);
    }
    return select;
}

bool Window::character_typed(std::int32_t) {
    return false;
}

bool Window::navigate(NavigationEvent const* event) {
    if (has_flag(style, WindowStyle::tooltip)) {
        return false;
    }
    auto const position = GuiPointerState::current_position();
    ViewsAtPointIterator iterator(this, &position);
    auto handled = false;
    while (!handled) {
        Point local;
        auto const view = iterator.next(&local);
        if (view.get() == nullptr) {
            break;
        }
        handled = view->navigate(event);
    }
    return handled;
}

bool Window::is_in_state(std::int32_t state) const {
    switch (static_cast<State>(state)) {
    case State::enabled:
    case State::selected:
    case State::focused:
        return active && is_application_active();
    case State::disabled:
        return !active || !is_application_active();
    default:
        return GUIObject::is_in_state(state);
    }
}

std::int32_t Window::integer_property(char const* name) const {
    auto const matches = [name](char const* candidate) { return std::strcmp(name, candidate) == 0; };
    if (matches("width")) {
        return rect.width;
    }
    if (matches("height")) {
        return rect.height;
    }
    if (matches("minwidth")) {
        return minimum_size.width;
    }
    if (matches("minheight")) {
        return minimum_size.height;
    }
    if (matches("backgroundcolor")) {
        return static_cast<std::int32_t>(background_color);
    }
    return 0;
}

bool Window::string_property(char const* name, std::string* result) {
    if (std::strcmp(name, "title") == 0) {
        result->assign(text);
        return true;
    }
    return GUIObject::string_property(name, result);
}

namespace {
constexpr std::int32_t UNSET_MINIMUM = -1;
}

void Window::place_corner_button(View& button, SkinStyle const* style, char const* rect_name, char const* origin_x_name, char const* origin_y_name) {
    Attachment attachment;
    Rect area;
    style->find_rect(rect_name, &area, true);
    auto const* origin_x = style->find_text(origin_x_name);
    if (origin_x != nullptr && *origin_x == "right") {
        attachment.right_margin = -(area.x + area.width);
        attachment.right = true;
        area.x = 0;
    }
    auto const* origin_y = style->find_text(origin_y_name);
    if (origin_y != nullptr && *origin_y == "bottom") {
        attachment.bottom_margin = -(area.y + area.height);
        attachment.bottom = true;
        area.y = 0;
    }
    button.set_rect(&area);
    button.set_attachment(attachment);
}

void Window::place_resize_border(View& border, std::int32_t size, Attachment const& attachment) {
    Rect const area = {.x = 0, .y = 0, .width = size, .height = size};
    border.set_rect(&area);
    border.set_attachment(attachment);
}

void Window::place_content_rect() {
    content_rect = rect;
    if (!has_flag(style, WindowStyle::titled)) {
        return;
    }
    auto const& insets = frame_insets;
    content_rect.x += insets.left;
    content_rect.y += insets.top;
    content_rect.width -= insets.left + insets.right;
    content_rect.height -= insets.bottom + insets.top;
}

void Window::invalidate_whole_window() {
    auto const total_width = rect.width + border.left + border.right;
    auto const total_height = rect.height + border.top + border.bottom;
    if (total_width <= 0 || total_height <= 0) {
        return;
    }
    repaint_needed = true;
    partial_repaint = true;
    dirty_rects.assign(1, Rect{.x = 0, .y = 0, .width = total_width, .height = total_height});
    if (requests_repaint) {
        request_repaint();
    }
}

void Window::resize_root_view(std::int32_t width, std::int32_t height) {
    Rect const area = {.x = 0, .y = 0, .width = width, .height = height};
    root_view->set_rect(&area);
}

void Window::set_title(std::string const& title) {
    set_title_text(title.c_str());
}

void Window::set_title_text(char const* title) {
    if (!set_text(title)) {
        return;
    }
    if (has_flag(style, WindowStyle::tooltip) && font != nullptr) {
        auto const horizontal_padding = static_cast<float>(title_insets.left + title_insets.right);
        auto const vertical_padding = static_cast<float>(title_insets.bottom + title_insets.top);
        auto const text_width = font->text_width(wide_text.data(), wide_text.size());
        auto const text_height = font->height();
        auto const width = static_cast<std::int32_t>(text_width + horizontal_padding);
        auto const height = static_cast<std::int32_t>(text_height + vertical_padding);
        auto const previous = rect;
        rect = {.x = 0, .y = 0, .width = std::max(minimum_size.width, width), .height = std::max(minimum_size.height, height)};
        place_content_rect();
        resize_root_view(rect.width, rect.height);
        apply_rect_change(&previous);
    }
    invalidate_whole_window();
}

void Window::reapply_skin(Skin* applied) {
    if (content_view != nullptr) {
        content_view->apply_skin_recursively(applied);
    }
    apply_skin(applied);
    if (!shown) {
        return;
    }
    invalidate_whole_window();
}

bool Window::restore_rect(std::string_view uuid, bool restores_size) {
    if (uuid.empty() || GuiState::instance() == nullptr) {
        return false;
    }
    Rect stored;
    if (!recent_data().find_window_rect(uuid, stored)) {
        return false;
    }
    set_frame(stored.x, stored.y, restores_size ? stored.width : rect.width, restores_size ? stored.height : rect.height);
    return true;
}

void Window::remember_rect(std::string_view uuid) const {
    if (uuid.empty() || GuiState::instance() == nullptr) {
        return;
    }
    recent_data().store_window_rect(uuid, rect);
}

void Window::set_frame(std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height) {
    auto const previous = rect;
    auto const framed_width = minimum_size.width > width ? minimum_size.width : width;
    auto const framed_height = minimum_size.height > height ? minimum_size.height : height;
    rect = {.x = x, .y = y, .width = framed_width, .height = framed_height};
    place_content_rect();
    resize_root_view(framed_width, framed_height);
    apply_rect_change(&previous);
}

void Window::set_minimum_size(std::int32_t width, std::int32_t height) {
    minimum_size = {.width = width, .height = height};
    if (rect.width >= width && rect.height >= height) {
        return;
    }
    auto const previous = rect;
    auto framed_width = rect.width;
    auto framed_height = height;
    if (rect.width <= width) {
        framed_height = rect.height > height ? rect.height : height;
        framed_width = width;
    }
    framed_width = width > framed_width ? width : framed_width;
    rect.width = framed_width;
    rect.height = framed_height;
    place_content_rect();
    resize_root_view(framed_width, framed_height);
    apply_rect_change(&previous);
}

void Window::set_content_rect(Point const* position, std::int32_t width, std::int32_t height) {
    auto const previous = rect;
    content_rect = {.x = position->x, .y = position->y, .width = width, .height = height};
    rect = content_rect;
    auto framed_width = rect.width;
    auto framed_height = rect.height;
    if (has_flag(style, WindowStyle::titled)) {
        auto const& insets = frame_insets;
        rect.x -= insets.left;
        rect.y -= insets.top;
        framed_width = insets.right + insets.left + rect.width;
        framed_height = insets.bottom + insets.top + rect.height;
        rect.width = framed_width;
        rect.height = framed_height;
    }
    resize_root_view(framed_width, framed_height);
    apply_rect_change(&previous);
}

void Window::apply_rect_change(Rect const* previous) {
    auto const size_changed = rect.width != previous->width || rect.height != previous->height;
    if (!size_changed && rect.x == previous->x && rect.y == previous->y) {
        return;
    }
    if (size_changed) {
        resized = true;
    }
    dragging = false;
    if (event_callback != nullptr) {
        Variant const value;
        send_window_event(WindowEvent::rect_changed, 0, &value);
    }
    if (!size_changed) {
        repaint_needed = true;
        if (requests_repaint) {
            request_repaint();
        }
        return;
    }
    auto const total_width = rect.width + border.left + border.right;
    auto const total_height = rect.height + border.top + border.bottom;
    if (total_width <= 0 || total_height <= 0) {
        return;
    }
    repaint_needed = true;
    partial_repaint = true;
    dirty_rects.assign(1, Rect{.x = 0, .y = 0, .width = total_width, .height = total_height});
    if (requests_repaint) {
        request_repaint();
    }
}

void Window::send_window_event(WindowEvent type, std::int32_t argument, Variant const* value) {
    if (GuiState::instance() == nullptr) {
        return;
    }
    GUIEvent event(static_cast<std::int32_t>(EventType::window), this);
    event.payload = EventArguments{.first = static_cast<std::int32_t>(type), .second = argument};
    event.first_parameter = *value;
    GuiState::instance()->send_event(event);
}

View* Window::content_view_object() {
    return content_view.get();
}

void Window::set_event_callback_object(RefObject* callback) {
    if (event_callback.get() == callback) {
        return;
    }
    event_callback = IntrusivePointer<RefObject>::retained(callback);
}

void Window::set_modal(bool modal) {
    auto requested = with_flag(style, WindowStyle::modal, modal);
    set_style(&requested);
}

void Window::set_centered(bool centered) {
    auto requested = with_flag(style, WindowStyle::centered, centered);
    set_style(&requested);
}

void Window::set_input_filter(bool enabled) {
    auto requested = with_flag(style, WindowStyle::input_filter, enabled);
    set_style(&requested);
}

void Window::release_view_mouse_capture() {
    auto* const captured = mouse_capture_view();
    if (captured != nullptr && captured->window == this) {
        set_mouse_capture_view(nullptr);
    }
}

void Window::set_focuses_default_view(bool focuses) {
    auto requested = with_flag(style, WindowStyle::without_default_focus, !focuses);
    set_style(&requested);
}

void Window::set_reachable_under_modal(bool enabled) {
    auto requested = with_flag(style, WindowStyle::reachable_under_modal, enabled);
    set_style(&requested);
}

void Window::set_closes_without_waiting(bool closes_without_waiting) {
    auto requested = with_flag(style, WindowStyle::closes_without_waiting, closes_without_waiting);
    set_style(&requested);
}

void Window::set_fires_update_events(bool fires) {
    if (fires_update_events == fires) {
        return;
    }
    fires_update_events = fires;
    update_animation_timer();
}

void Window::set_minimum_content_size(std::int32_t width, std::int32_t height) {
    auto minimum_width = width > 0 ? width : 0;
    auto minimum_height = height > 0 ? height : 0;
    if (has_flag(style, WindowStyle::titled)) {
        minimum_width = frame_insets.left + minimum_width + frame_insets.right;
        minimum_height = frame_insets.top + minimum_height + frame_insets.bottom;
    }
    set_minimum_size(minimum_width, minimum_height);
}

bool Window::load(JobState& job, FilePath const& path, RefObject* object_callback, RefObject* window_callback) {
    std::string value;
    std::string second;
    auto file = open_file(path);
    auto result = false;
    if (file == nullptr) {
        job.add_path_error_formatted(path, "%s", "Cannot find file");
    } else {
        auto completed = false;
        {
            XMLDocumentScope scope;
            auto& document = scope.document;
            auto error = document.load(file.get());
            if (error != nullptr) {
                job.add_path_error_formatted(path, "%s", "Cannot parse XML file");
                error.reset();
                result = true;
            } else {
                auto* root = document.root.get();
                XMLTagElement* gui = nullptr;
                if (root != nullptr && root->has_name("root")) {
                    gui = root->find_tag_element("gui");
                }
                if (gui == nullptr) {
                    job.add_path_error_formatted(path, "%s", "Unknown file format");
                } else if (!gui->get_attribute("version", value)) {
                    job.add_path_error_formatted(path, "%s", "No version information");
                } else if (value != "1.0") {
                    job.add_path_error_formatted(path, "%s", "Unsupported version");
                } else {
                    auto window_expected = true;
                    auto window_loaded = false;
                    auto content_defined = false;
                    auto views_loaded = false;
                    std::int32_t content_height = 0;
                    std::int32_t content_width = 0;
                    std::int32_t content_y = 0;
                    std::int32_t content_x = 0;
                    std::int32_t total_y = 0;
                    std::int32_t total_x = 0;
                    std::int32_t total_height = 0;
                    std::int32_t total_width = 0;
                    std::int32_t minimum_height = UNSET_MINIMUM;
                    std::int32_t minimum_width = UNSET_MINIMUM;
                    auto proceed = true;
                    auto windows = gui->tag_elements();
                    while (true) {
                        auto* element = windows.next();
                        result = proceed;
                        if (element == nullptr || !result) {
                            break;
                        }
                        if (!window_expected || !element->has_name("window")) {
                            report_unexpected_tag(job, path, element);
                            windows.next();
                            result = false;
                            break;
                        }
                        if (element->get_attribute("layout", value)) {
                            add_job_warning_formatted(job,"%s: 'layout' attribute deprecated, use 'style' attribute instead", path.text.c_str());
                        } else if (!element->get_attribute("style", value)) {
                            value.clear();
                        }
                        if (element->get_attribute("totalwidth", value) && element->get_attribute("totalheight", second)) {
                            total_width = to_int32(value.c_str());
                            total_height = to_int32(second.c_str());
                            window_loaded = true;
                        } else {
                            if (!element->get_attribute("contentwidth", value) || !element->get_attribute("contentheight", second)) {
                                job.add_path_error_formatted(path, "%s", "window tag attribute error");
                                content_defined = false;
                                proceed = false;
                                continue;
                            }
                            content_width = to_int32(value.c_str());
                            content_height = to_int32(second.c_str());
                            window_loaded = false;
                            content_defined = true;
                        }
                        if (element->get_attribute("totalx", value)) {
                            total_x = to_int32(value.c_str());
                        }
                        if (element->get_attribute("totaly", value)) {
                            total_y = to_int32(value.c_str());
                        }
                        if (element->get_attribute("contentx", value)) {
                            content_x = to_int32(value.c_str());
                        }
                        if (element->get_attribute("contenty", value)) {
                            content_y = to_int32(value.c_str());
                        }
                        WindowStyle requested_style{};
                        if (element->get_attribute("moveable", value)) {
                            requested_style = is_true(value) ? WindowStyle::movable : WindowStyle{};
                        }
                        if (element->get_attribute("closeable", value) && is_true(value)) {
                            requested_style |= WindowStyle::closable;
                        }
                        if (element->get_attribute("resizable", value) && is_true(value)) {
                            requested_style |= WindowStyle::resizable;
                        }
                        if (element->get_attribute("centered", value) && is_true(value)) {
                            requested_style |= WindowStyle::centered;
                        }
                        if (element->get_attribute("mincontentwidth", value)) {
                            minimum_width = to_int32(value.c_str());
                        }
                        if (element->get_attribute("mincontentheight", value)) {
                            minimum_height = to_int32(value.c_str());
                        }
                        auto titled = true;
                        if (element->get_attribute("border", value)) {
                            titled = is_true(value);
                        }
                        requested_style |= titled ? WindowStyle::titled : WindowStyle{};
                        if (element->get_attribute("alwaysactive", value) && is_true(value)) {
                            requested_style |= WindowStyle::always_active;
                        }
                        if (element->get_attribute("basewindow", value) && is_true(value)) {
                            requested_style = (requested_style & ~WindowStyle::topmost) | WindowStyle::base_window;
                        }
                        if (element->get_attribute("topmost", value) && is_true(value)) {
                            requested_style = (requested_style & ~(WindowStyle::base_window | WindowStyle::topmost)) | WindowStyle::topmost;
                        }
                        if (element->get_attribute("alphachannel", value) && !is_true(value)) {
                            requested_style |= WindowStyle::without_alpha_channel;
                        }
                        if (element->get_attribute("fading", value) && !is_true(value)) {
                            requested_style |= WindowStyle::without_fading;
                        }
                        if (element->get_attribute("shadow", value) && !is_true(value)) {
                            requested_style |= WindowStyle::without_shadow;
                        }
                        auto requested = requested_style;
                        set_style(&requested);
                        auto const factor = scale();
                        if (window_loaded) {
                            total_x = scaled_rounded(total_x, factor);
                            total_y = scaled_rounded(total_y, factor);
                            total_width = scaled_rounded(total_width, factor);
                            total_height = scaled_rounded(total_height, factor);
                            set_frame(total_x, total_y, total_width, total_height);
                        } else if (content_defined) {
                            content_x = scaled_rounded(content_x, factor);
                            content_y = scaled_rounded(content_y, factor);
                            content_width = scaled_rounded(content_width, factor);
                            content_height = scaled_rounded(content_height, factor);
                            Point const position = {.x = content_x, .y = content_y};
                            set_content_rect(&position, content_width, content_height);
                        }
                        if (minimum_width != UNSET_MINIMUM || minimum_height != UNSET_MINIMUM) {
                            minimum_width = scaled_rounded(minimum_width, factor);
                            minimum_height = scaled_rounded(minimum_height, factor);
                            set_minimum_content_size(minimum_width, minimum_height);
                        }
                        if (element->get_attribute("title", value)) {
                            set_title(value);
                        }
                        auto sections = element->tag_elements();
                        while (true) {
                            auto* section = sections.next();
                            if (section == nullptr || !proceed) {
                                break;
                            }
                            if (!section->has_name("views") || views_loaded) {
                                report_unexpected_tag(job, path, section);
                                sections.next();
                                proceed = false;
                                break;
                            }
                            auto views = section->tag_elements();
                            while (true) {
                                auto* view = views.next();
                                if (view == nullptr || !proceed) {
                                    break;
                                }
                                if (view->has_name("view")) {
                                    proceed = create_view(job, path, view, content_view_object(), object_callback);
                                }
                            }
                            views_loaded = true;
                        }
                        window_expected = false;
                        window_loaded = true;
                    }
                    completed = window_loaded && result;
                }
            }
        }
        if (completed) {
            center_captions_on_controls(content_view_object());
            set_event_callback_object(window_callback);
            GUIObject::set_event_callback_object(object_callback);
        }
        file.reset();
    }
    return result;
}

bool Window::is_captioned_control(View* view) {
    if (auto* field = view->as_text_field_view(); field != nullptr) {
        return field->value_type != TextFieldValueType::multiline;
    }
    if (auto* slider = view->as_slider_view(); slider != nullptr) {
        return !slider->vertical;
    }
    return view->as_combo_box_view() != nullptr || view->as_color_field_view() != nullptr || view->as_spin_button_view() != nullptr;
}

View* Window::captioned_control(View* container, LabelView const* label) {
    auto const& caption = label->rect;
    auto const center = caption.y + caption.height / 2;
    View* nearest = nullptr;
    auto nearest_offset = INT32_MAX;
    auto nearest_gap = INT32_MAX;
    for (auto const& child : container->child_views) {
        auto* control = child.get();
        auto const& area = control->rect;
        if (!is_captioned_control(control) || center < area.y || center >= area.y + area.height) {
            continue;
        }
        auto const gap = std::max(area.x - (caption.x + caption.width), caption.x - (area.x + area.width));
        if (gap < 0 || gap > area.height) {
            continue;
        }
        auto const offset = std::abs(caption.y * 2 + caption.height - (area.y * 2 + area.height));
        if (offset < nearest_offset || (offset == nearest_offset && gap < nearest_gap)) {
            nearest = control;
            nearest_offset = offset;
            nearest_gap = gap;
        }
    }
    return nearest;
}

void Window::center_on_row(LabelView* label, View const* control) {
    auto attachment = label->attachment;
    attachment.top = control->attachment.top;
    attachment.bottom = control->attachment.bottom;
    attachment.top_margin = control->attachment.top_margin;
    attachment.bottom_margin = control->attachment.bottom_margin;
    label->set_vertical_alignment(LabelAlignment::fill);
    label->set_attachment(attachment);
    Rect const row = {.x = label->rect.x, .y = control->rect.y, .width = label->rect.width, .height = control->rect.height};
    label->set_rect(&row);
}

void Window::center_captions_on_controls(View* container) {
    for (auto const& child : container->child_views) {
        auto* view = child.get();
        center_captions_on_controls(view);
        auto* label = view->as_label_view();
        if (label == nullptr || label->vertical_alignment != LabelAlignment::start) {
            continue;
        }
        if (auto const* control = captioned_control(container, label); control != nullptr) {
            center_on_row(label, control);
        }
    }
}

void Window::apply_skin_style(Skin* skin, SkinClass*, SkinStyle const* skin_style) {
    frame_insets = {};
    skin_style->find_insets("clientBorder", &frame_insets, true);
    visible_insets = {};
    skin_style->find_insets("minVisibleBorder", &visible_insets, true);
    border = {};
    shadow_size = 0;
    shadow_offset = {};
    if (!has_flag(style, WindowStyle::without_shadow)) {
        skin_style->find_integer("shadowRange", &shadow_size, true);
        skin_style->find_point("shadowOffset", &shadow_offset, true);
        if (current_parameters()->head_mounted) {
            auto const factor = scale();
            shadow_size = scaled_rounded(4, factor);
            auto const offset = scaled_rounded(1, factor);
            shadow_offset = {.x = offset, .y = offset};
        }
        border = {.top = std::max(shadow_size - shadow_offset.y, 0),
                  .left = std::max(shadow_size - shadow_offset.x, 0),
                  .bottom = std::max(shadow_size + shadow_offset.y, 0),
                  .right = std::max(shadow_size + shadow_offset.x, 0)};
    }
    title_insets = {};
    if (has_flag(style, WindowStyle::tooltip)) {
        skin_style->find_insets("tooltipInsets", &title_insets, true);
    }
    skin->find_color("background", &background_color);
    auto found_font = skin_style->find_font("font");
    font = std::move(found_font);
    if (content_view != nullptr) {
        content_view->set_attachment({.left = true,
                                      .right = true,
                                      .top = true,
                                      .bottom = true,
                                      .left_margin = frame_insets.left,
                                      .right_margin = frame_insets.right,
                                      .top_margin = frame_insets.top,
                                      .bottom_margin = frame_insets.bottom});
    }
    update_move_view();
    if (resize_views[0] != nullptr) {
        place_corner_button(*resize_views[0], skin_style, "resizeButtonRect", "resizeButtonOriginX", "resizeButtonOriginY");
    }
    auto const border_size = static_cast<std::int32_t>(scale() * 6.0f);
    if (resize_views[1] != nullptr) {
        place_resize_border(*resize_views[1], border_size,
                            {.left = true, .right = true, .bottom = true, .left_margin = border_size, .right_margin = border_size});
    }
    if (resize_views[2] != nullptr) {
        place_resize_border(*resize_views[2], border_size, {.left = true, .bottom = true});
    }
    if (resize_views[6] != nullptr) {
        place_resize_border(*resize_views[6], border_size,
                            {.left = true, .top = true, .bottom = true, .top_margin = border_size, .bottom_margin = border_size});
    }
    if (resize_views[3] != nullptr) {
        place_resize_border(*resize_views[3], border_size,
                            {.right = true, .top = true, .bottom = true, .top_margin = border_size, .bottom_margin = border_size});
    }
    if (resize_views[7] != nullptr) {
        place_resize_border(*resize_views[7], border_size,
                            {.left = true, .right = true, .top = true, .left_margin = border_size, .right_margin = border_size});
    }
    if (resize_views[5] != nullptr) {
        place_resize_border(*resize_views[5], border_size, {.left = true, .top = true});
    }
    if (resize_views[4] != nullptr) {
        place_resize_border(*resize_views[4], border_size, {.right = true, .top = true});
    }
    if (close_button_view != nullptr) {
        place_corner_button(*close_button_view, skin_style, "closeButtonRect", "closeButtonOriginX", "closeButtonOriginY");
    }
    resized = true;
    auto const previous = rect;
    rect = content_rect;
    if (has_flag(style, WindowStyle::titled)) {
        rect.x -= frame_insets.left;
        rect.y -= frame_insets.top;
        rect.width = frame_insets.right + frame_insets.left + rect.width;
        rect.height = frame_insets.bottom + frame_insets.top + rect.height;
    }
    resize_root_view(rect.width, rect.height);
    apply_rect_change(&previous);
    invalidate_whole_window();
}

namespace {
void place_content(Window& window, Rect const& content) {
    auto const previous = window.rect;
    window.content_rect = content;
    window.rect = window.content_rect;
    if (has_flag(window.style, WindowStyle::titled)) {
        auto const& insets = window.frame_insets;
        window.rect = {.x = window.rect.x - insets.left,
                       .y = window.rect.y - insets.top,
                       .width = insets.right + insets.left + window.rect.width,
                       .height = insets.bottom + insets.top + window.rect.height};
    }
    window.publish_rect(previous);
}
}

void Window::publish_rect(Rect const& previous) {
    Rect const root = {.x = 0, .y = 0, .width = rect.width, .height = rect.height};
    root_view->set_rect(&root);
    apply_rect_change(&previous);
}

bool Window::ResizeView::mouse_cursor(Point const*, IntrusivePointer<SystemCursor>* cursor) {
    auto type = SystemCursorType::diagonal_down_resize;
    switch (edge) {
    case ResizeEdge::top:
    case ResizeEdge::bottom:
        type = SystemCursorType::vertical_resize;
        break;
    case ResizeEdge::left:
    case ResizeEdge::right:
        type = SystemCursorType::horizontal_resize;
        break;
    case ResizeEdge::bottom_left:
    case ResizeEdge::top_right:
        type = SystemCursorType::diagonal_up_resize;
        break;
    case ResizeEdge::top_left:
    case ResizeEdge::bottom_right:
        type = SystemCursorType::diagonal_down_resize;
        break;
    }
    cursor->reset(SystemCursor::for_type(type).release_ownership());
    return true;
}

bool Window::ResizeView::mouse_moved(Point const* point) {
    if (!pressed || !dragging) {
        return true;
    }
    Point screen;
    view_to_screen(point, &screen);
    resize_window(screen.x - drag_start.x, screen.y - drag_start.y, &start_content_rect, &start_rect);
    return true;
}

bool Window::ResizeView::mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const*) {
    if (button != MouseButton::left) {
        return true;
    }
    if (!pressed && down) {
        if (auto* const window = this->window; window != nullptr) {
            start_content_rect = window->content_rect;
            start_rect = window->rect;
            view_to_screen(point, &drag_start);
        }
    }
    if (pressed == down) {
        return true;
    }
    if (!down) {
        dragging = false;
        pressed = false;
        return true;
    }
    pressed = true;
    dragging = true;
    return true;
}

bool Window::ResizeView::key_down(KeyCode key, std::int32_t, KeyAction action) {
    if (!has_focus()) {
        return false;
    }
    auto horizontal = 0.0f;
    auto vertical = 0.0f;
    switch (key) {
    case KeyCode::up:
        vertical = -1.0f;
        break;
    case KeyCode::down:
        vertical = 1.0f;
        break;
    case KeyCode::left:
        horizontal = -1.0f;
        break;
    case KeyCode::right:
        horizontal = 1.0f;
        break;
    default:
        return false;
    }
    if (action == KeyAction::released) {
        return true;
    }
    auto* const window = this->window;
    if (window == nullptr) {
        return true;
    }
    auto const step = scale() * 10.0f;
    auto const horizontal_step = horizontal * step;
    auto const vertical_step = vertical * step;
    resize_window(round_to_integer(horizontal_step), round_to_integer(vertical_step), &window->content_rect, &window->rect);
    return true;
}

bool Window::ResizeView::navigate(NavigationEvent const* event) {
    View& base = *this;
    if (!base.has_focus()) {
        return false;
    }
    if (event->command != NavigationCommand::stick || !event->stick_active) {
        return false;
    }
    auto* const owner = base.window;
    if (owner == nullptr) {
        return false;
    }
    auto const magnitude = event->magnitude;
    auto const squared = magnitude * magnitude;
    auto const step = scale() * 20.0f;
    auto const horizontal_delta = static_cast<std::int32_t>(step * (squared * event->direction_x));
    auto const vertical_delta = static_cast<std::int32_t>(step * (event->direction_y * -(magnitude * magnitude)));
    if ((horizontal_delta | vertical_delta) == 0) {
        return true;
    }
    auto const area = base.visible_screen_rect();
    auto const pointer = GuiPointerState::current_position();
    auto const content_before = owner->content_rect;
    auto const contains_pointer = pointer.x >= area.x && pointer.y >= area.y && area.x + area.width > pointer.x;
    resize_window(horizontal_delta, vertical_delta, &content_before, &owner->rect);
    if (!contains_pointer) {
        return true;
    }
    if (area.height + area.y <= pointer.y) {
        return true;
    }
    Point const target = {.x = owner->content_rect.width - content_before.width + pointer.x,
                          .y = owner->content_rect.height - content_before.height + pointer.y};
    warp_pointer(&target);
    return true;
}

void Window::ResizeView::resize_window(std::int32_t horizontal_delta, std::int32_t vertical_delta, Rect const* content_rect, Rect const* window_rect) {
    auto* const window = this->window;
    if (window == nullptr) {
        return;
    }
    auto moves_left = false;
    auto moves_top = false;
    switch (edge) {
    case ResizeEdge::top:
        horizontal_delta = 0;
        moves_top = true;
        break;
    case ResizeEdge::bottom:
        horizontal_delta = 0;
        break;
    case ResizeEdge::left:
        vertical_delta = 0;
        moves_left = true;
        break;
    case ResizeEdge::right:
        vertical_delta = 0;
        break;
    case ResizeEdge::top_left:
        moves_top = true;
        moves_left = true;
        break;
    case ResizeEdge::bottom_left:
        moves_left = true;
        break;
    case ResizeEdge::top_right:
        moves_top = true;
        break;
    case ResizeEdge::bottom_right:
        break;
    }
    if ((horizontal_delta | vertical_delta) == 0) {
        return;
    }
    Rect content = *content_rect;
    if (horizontal_delta != 0) {
        content.x = (moves_left ? horizontal_delta : 0) + content_rect->x;
        auto const change = moves_left ? -horizontal_delta : horizontal_delta;
        auto const minimum = window->minimum_size.width - (window->frame_insets.left + window->frame_insets.right);
        content.width = std::max(change + content_rect->width, minimum);
    }
    if (vertical_delta != 0) {
        content.y = (moves_top ? vertical_delta : 0) + content_rect->y;
        auto const change = moves_top ? -vertical_delta : vertical_delta;
        auto const minimum = window->minimum_size.height - (window->frame_insets.top + window->frame_insets.bottom);
        content.height = std::max(change + content_rect->height, minimum);
    }
    place_content(*window, content);
    auto const screen = *screen_size();
    auto clamped_width = std::min(screen.width, window->rect.width);
    auto clamped_height = std::min(screen.height, window->rect.height);
    auto position = window->constrained_position({.x = window->rect.x, .y = window->rect.y}, clamped_width, screen);
    auto adjusted = false;
    if (horizontal_delta != 0 && moves_left) {
        auto const right = position.x + clamped_width;
        auto const original_right = window_rect->x + window_rect->width;
        if (original_right != right) {
            content.x = content.x + original_right - right;
            adjusted = true;
        }
    }
    if (vertical_delta != 0 && moves_top) {
        auto const bottom = position.y + clamped_height;
        auto const original_bottom = window_rect->y + window_rect->height;
        if (original_bottom != bottom) {
            content.y = content.y + original_bottom - bottom;
            adjusted = true;
        }
    }
    if (adjusted) {
        place_content(*window, content);
        clamped_width = std::min(screen.width, window->rect.width);
        clamped_height = std::min(screen.height, window->rect.height);
        position = window->constrained_position({.x = window->rect.x, .y = window->rect.y}, clamped_width, screen);
    }
    auto const previous = window->rect;
    window->rect = {.x = position.x,
                    .y = position.y,
                    .width = std::max(window->minimum_size.width, clamped_width),
                    .height = std::max(window->minimum_size.height, clamped_height)};
    window->content_rect = window->rect;
    if (has_flag(window->style, WindowStyle::titled)) {
        auto const& insets = window->frame_insets;
        window->content_rect = {.x = window->content_rect.x + insets.left,
                                .y = window->content_rect.y + insets.top,
                                .width = window->content_rect.width - (insets.left + insets.right),
                                .height = window->content_rect.height - (insets.bottom + insets.top)};
    }
    window->publish_rect(previous);
}

Point Window::constrained_position(Point const& position, std::int32_t width, Size const& screen) const {
    auto const& insets = visible_insets;
    auto const y = position.y < 0 ? 0 : position.y + std::min(screen.height - position.y - insets.top, 0);
    if (position.x < 0) {
        auto const hidden = insets.right - (width + position.x);
        return {.x = (hidden > 0 ? hidden : 0) + position.x, .y = y};
    }
    if (width + position.x <= screen.width) {
        return {.x = position.x, .y = y};
    }
    auto const x = screen.width - position.x < insets.left ? screen.width - insets.left : position.x;
    return {.x = x, .y = y};
}

bool Window::is_open() const {
    return shown && !fading_out;
}

void Window::show_unless_open() {
    if (!is_open()) {
        show();
    }
}

void Window::set_requests_repaint(bool attached) {
    if (requests_repaint == attached) {
        return;
    }
    if (focus_state != nullptr) {
        if (attached) {
            focus_state->restore_textures();
        } else {
            focus_state->release_textures();
        }
    }
    requests_repaint = attached;
}

void Window::set_visible(bool visible) {
    auto const window_style = style;
    if (!visible) {
        if (!shown || fading_out) {
            return;
        }
        fading_in = false;
        fading_out = true;
        dragging = false;
        centers_on_activation = true;
        active = false;
        buttons_down = {};
        if (auto* capture = mouse_capture_view(); capture != nullptr && capture->window == this) {
            set_mouse_capture_view(nullptr);
        }
        fire_event(WindowEvent::hidden, 0, Variant{}, Variant{});
        if (has_flag(window_style, WindowStyle::without_fading)) {
            shown = false;
            send_close_event();
            return;
        }
        update_animation_timer();
        return;
    }
    if (shown && fading_in) {
        return;
    }
    shown = true;
    fading_in = true;
    fading_out = false;
    auto const position = constrained_position({.x = rect.x, .y = rect.y}, rect.width, *screen_size());
    if (position.x != rect.x || position.y != rect.y) {
        set_frame(position.x, position.y, rect.width, rect.height);
    }
    if (!has_flag(window_style, WindowStyle::without_fading)) {
        update_animation_timer();
    } else {
        repaint_needed = true;
        if (requests_repaint) {
            request_repaint();
        }
    }
    fire_event(WindowEvent::shown, 0, Variant{}, Variant{});
}

void Window::constrain_to_screen() {
    auto const position = constrained_position({.x = rect.x, .y = rect.y}, rect.width, *screen_size());
    if (position.x == rect.x && position.y == rect.y) {
        return;
    }
    set_frame(position.x, position.y, rect.width, rect.height);
}

void Window::refresh_after_focus_change() {
    DefaultViewFinder finder;
    content_view->iterate(&finder);
    auto* const found = finder.found_view.get();
    if (default_view_reference != nullptr) {
        if (found == default_view_reference.get()) {
            return;
        }
        if (default_view_reference->window == this) {
            default_view_reference->invalidate_area(nullptr);
        }
        default_view_reference.reset();
    }
    if (found != default_view_reference.get()) {
        default_view_reference = IntrusivePointer<View>::retained(found);
    }
}

IntrusivePointer<View> Window::default_view() {
    refresh_after_focus_change();
    return default_view_reference;
}

void Window::focus_default_view() {
    if (auto* button = default_button_view.get(); button != nullptr) {
        if (button->accepts_focus()) {
            if ((default_button_view->flags & static_cast<std::uint32_t>(ViewFlag::focusable)) != 0 && default_button_view->is_shown()) {
                set_focus_view(default_button_view.get(), FocusReason::first_view);
                return;
            }
        }
    }
    FindNextFocusViewIterator searcher(root_view.get(), nullptr, true, false);
    root_view->iterate(&searcher);
    auto* found = searcher.first_view;
    if (found != nullptr) {
        set_focus_view(found, FocusReason::first_view);
    }
}

View* Window::find_first_focus_view(View* root, bool requires_focusable) {
    FindNextFocusViewIterator searcher(root, nullptr, requires_focusable, false);
    root_view->iterate(&searcher);
    return searcher.first_view;
}

View* Window::find_last_focus_view(View* root, bool requires_focusable) {
    FindNextFocusViewIterator searcher(root, nullptr, requires_focusable, false);
    root_view->iterate(&searcher);
    return searcher.last_view;
}

View* Window::find_previous_focus_view(View* root, View* current, bool requires_focusable, bool wraps) {
    FindNextFocusViewIterator searcher(root, current, requires_focusable, wraps);
    root_view->iterate(&searcher);
    return searcher.previous_view;
}

View* Window::find_next_focus_view(View* root, View* current, bool requires_focusable, bool wraps) {
    FindNextFocusViewIterator searcher(root, current, requires_focusable, wraps);
    root_view->iterate(&searcher);
    return searcher.next_view;
}

void Window::bring_to_front() {
    send_activate_event();
}

void Window::set_active(bool activated) {
    if (active == activated) {
        return;
    }
    active = activated;
    if (!activated) {
        auto focus = retained_focus_view();
        if (focus.get() != nullptr && focus->window == this) {
            set_focus_view(nullptr, FocusReason::pointer);
        }
    } else if (centers_on_activation && has_flag(style, WindowStyle::centered)) {
        centers_on_activation = false;
        auto const width = rect.width;
        auto const height = rect.height;
        auto const& screen = *screen_size();
        Point const centered = {.x = (screen.width - width) / 2, .y = (screen.height - height) / 2};
        auto const position = constrained_position(centered, rect.width, *screen_size());
        set_frame(position.x, position.y, width, height);
    }
    fading_in = true;
    update_animation_timer();
    if (auto const* window_style = skin_style(); window_style != nullptr) {
        bool updates_title = false;
        if (window_style->find_boolean("updateTitleOnActivationChange", &updates_title)) {
            Rect const title = {.x = 0, .y = 0, .width = rect.width, .height = frame_insets.top};
            if (title.width >= 1 && title.height >= 1) {
                invalidate(true, &title);
            }
        }
    }
    RepaintObjectSearcher broadcast(true);
    root_view->broadcast(&broadcast);
}

void Window::reset_mouse_state() {
    buttons_down = {};
    dragging = false;
    if (auto* capture = mouse_capture_view(); capture != nullptr && capture->window == this) {
        set_mouse_capture_view(nullptr);
    }
}

bool Window::fire_event(WindowEvent type, std::int32_t argument, Variant const& first, Variant const& second) {
    auto* callback = event_callback.get();
    if (callback == nullptr) {
        return false;
    }
    auto const first_copy = first;
    auto const second_copy = second;
    return static_cast<WindowEventCallback*>(callback)->handle_window_event(this, type, argument, &first_copy, &second_copy);
}

bool Window::fire_input_event(EventType type, void const* data) {
    return fire_event(WindowEvent::input, static_cast<std::int32_t>(type), Variant{}, Variant{data});
}

void Window::fire_activated_event(std::int32_t argument) {
    if (!shown || fading_out || hide_requested) {
        return;
    }
    if (fire_event(WindowEvent::close_requested, argument, Variant{}, Variant{})) {
        return;
    }
    if (!shown || fading_out) {
        return;
    }
    hide();
}

void Window::fire_mouse_entered() {
    fire_event(WindowEvent::mouse_entered, 0, Variant{}, Variant{});
}

void Window::fire_mouse_exited() {
    fire_event(WindowEvent::mouse_exited, 0, Variant{}, Variant{});
}

void Window::dispatch_scroll(WheelMotion const* motion, Point const* point) {
    ViewsAtPointIterator iterator(this, point);
    for (;;) {
        Point local;
        auto view = iterator.next(&local);
        if (view.get() == nullptr) {
            break;
        }
        auto const handled = view->mouse_wheel(motion);
        if (handled) {
            break;
        }
    }
}

bool Window::dispatch_gesture(std::uint8_t gesture, Point const* point, float amount) {
    ViewsAtPointIterator iterator(this, point);
    auto found = false;
    for (;;) {
        Point local;
        auto view = iterator.next(&local);
        if (view.get() == nullptr) {
            break;
        }
        auto const handled = view->gesture(gesture, &local, amount);
        if (handled) {
            found = true;
            break;
        }
    }
    return found;
}

bool Window::ResizeView::accepts_focus() {
    if (!corner) {
        return false;
    }
    return is_enabled();
}

namespace {
KeyModifier pointer_modifiers() {
    auto modifiers = with_flag(KeyModifier{}, KeyModifier::shift, is_key_pressed(KeyCode::shift));
    modifiers = with_flag(modifiers, KeyModifier::alt, is_key_pressed(KeyCode::alt));
    return with_flag(modifiers, KeyModifier::command, is_key_pressed(KeyCode::command));
}

bool send_view_button(View* view, MouseButton button, ButtonAction state, Point const* local, KeyModifier modifiers) {
    return view->mouse_button(button, state != ButtonAction::released, local, &modifiers);
}
}

bool Window::is_zoomed() const {
    return zoom != 1.0 && std::fabs(zoom) >= 0x1p-22;
}

Vector2<double> Window::unzoomed_screen_point(Point const* point) const {
    auto x = static_cast<double>(point->x);
    auto y = static_cast<double>(point->y);
    if (is_zoomed()) {
        auto const center_x = static_cast<double>(rect.x) + static_cast<double>(rect.width) * 0.5;
        auto const center_y = static_cast<double>(rect.y) + static_cast<double>(rect.height) * 0.5;
        x = center_x + (x - center_x) / zoom;
        y = center_y + (y - center_y) / zoom;
    }
    return {.x = x, .y = y};
}

Point Window::window_local_point(Point const* point) const {
    auto const unzoomed = unzoomed_screen_point(point);
    return {.x = static_cast<std::int32_t>(unzoomed.x - static_cast<double>(rect.x)),
            .y = static_cast<std::int32_t>(unzoomed.y - static_cast<double>(rect.y))};
}

bool Window::inside_window_rect(Point const& local) const {
    return local.x >= 0 && local.x < rect.width && local.y >= 0 && local.y < rect.height;
}

IntrusivePointer<View> Window::find_hover_view(Point const* point) {
    IntrusivePointer<View> result;
    if (dragging) {
        Point const delta = {.x = point->x - drag_anchor.x, .y = point->y - drag_anchor.y};
        if (delta.x == 0 && delta.y == 0) {
            return result;
        }
        auto const x = delta.x + rect.x;
        auto const y = delta.y + rect.y;
        auto const* screen = screen_size();
        std::int32_t moved_y = 0;
        if (y >= 0) {
            auto const room = (screen->height - y) - visible_insets.top;
            moved_y = (room < 0 ? room : 0) + y;
        }
        std::int32_t moved_x = 0;
        if (x < 0) {
            auto const room = visible_insets.right - (x + rect.width);
            moved_x = (room > 0 ? room : 0) + x;
        } else {
            moved_x = x;
            if (screen->width < x + rect.width) {
                moved_x = (screen->width - x) < visible_insets.left ? screen->width - visible_insets.left : x;
            }
        }
        Rect const previous = rect;
        auto const width = minimum_size.width > rect.width ? minimum_size.width : rect.width;
        auto const height = minimum_size.height > rect.height ? minimum_size.height : rect.height;
        rect = {.x = moved_x, .y = moved_y, .width = width, .height = height};
        content_rect = rect;
        if (has_flag(style, WindowStyle::titled)) {
            content_rect.x += frame_insets.left;
            content_rect.y += frame_insets.top;
            content_rect.width -= frame_insets.left + frame_insets.right;
            content_rect.height -= frame_insets.bottom + frame_insets.top;
        }
        Rect const root_area = {.x = 0, .y = 0, .width = width, .height = height};
        root_view->set_rect(&root_area);
        apply_rect_change(&previous);
        dragging = true;
        drag_anchor = {.x = (moved_x - x) + point->x, .y = (moved_y - y) + point->y};
        return result;
    }
    auto capture = retained_mouse_capture_view();
    if (capture.get() == nullptr || capture->window != this) {
        ViewsAtPointIterator iterator(this, point);
        Point local;
        while (true) {
            auto found = iterator.next(&local);
            result = std::move(found);
            if (result.get() == nullptr) {
                break;
            }
            if (result->mouse_moved(&local)) {
                break;
            }
            result.reset();
        }
        return result;
    }
    auto const unzoomed = unzoomed_screen_point(point);
    auto* view = capture.get();
    auto local_x = static_cast<std::int32_t>(unzoomed.x - static_cast<double>(rect.x)) - view->rect.x;
    auto local_y = static_cast<std::int32_t>(unzoomed.y - static_cast<double>(rect.y)) - view->rect.y;
    for (auto const* parent = view->parent_view; parent != nullptr; parent = parent->parent_view) {
        local_x = (local_x - parent->rect.x) - (parent->insets.left + parent->child_origin.x);
        local_y = (local_y - parent->rect.y) - (parent->insets.top + parent->child_origin.y);
    }
    Point const local = {.x = local_x, .y = local_y};
    view->mouse_moved(&local);
    capture = retained_mouse_capture_view();
    if (capture.get() != nullptr && capture->window == this) {
        assign_view_reference(result, capture);
    }
    return result;
}

bool Window::mouse_button(MouseButton button, ButtonAction button_state, Point const* point) {
    auto const entry_style = style;
    auto const modifiers = pointer_modifiers();
    if (button < MouseButton::left || button > MouseButton::middle) {
        return false;
    }
    if (button_state != ButtonAction::released && button_state != ButtonAction::pressed && button_state != ButtonAction::double_clicked) {
        return false;
    }
    auto& button_down = buttons_down[static_cast<std::size_t>(button) - static_cast<std::size_t>(MouseButton::left)];
    if (button_state == ButtonAction::double_clicked) {
        ViewsAtPointIterator iterator(this, point);
        bool result = false;
        Point local;
        while (true) {
            auto found = iterator.next(&local);
            if (found.get() == nullptr) {
                break;
            }
            auto const handled = found->mouse_double_click(button, &local);
            if (handled) {
                result = true;
                break;
            }
            auto capture = retained_mouse_capture_view();
            auto const captured_here = capture.get() != nullptr && capture->window == this;
            if (!captured_here) {
                set_mouse_capture_view(found.get());
            }
            auto const pressed = send_view_button(found.get(), button, ButtonAction::pressed, &local, modifiers);
            if (captured_here || pressed) {
                result = pressed ? true : result;
            } else {
                set_mouse_capture_view(nullptr);
            }
        }
        return result;
    }
    if (button_state == ButtonAction::released) {
        button_down = false;
        if (button == MouseButton::left && dragging) {
            dragging = false;
            return true;
        }
        auto capture = retained_mouse_capture_view();
        if (capture.get() == nullptr) {
            ViewsAtPointIterator iterator(this, point);
            Point local;
            auto found = iterator.next(&local);
            auto const result = found.get() != nullptr && send_view_button(found.get(), button, ButtonAction::released, &local, modifiers);
            found = {};
            return result;
        }
        ViewReference target;
        if (capture->window == this) {
            assign_view_reference(target, capture);
        }
        if (!buttons_down[0] && !buttons_down[1] && !buttons_down[2]) {
            set_mouse_capture_view(nullptr);
        }
        if (target.get() == nullptr) {
            return false;
        }
        Point local;
        screen_to_view(target.get(), point, &local);
        return send_view_button(target.get(), button, ButtonAction::released, &local, modifiers);
    }
    button_down = true;
    send_activate_event();
    auto capture = retained_mouse_capture_view();
    if (capture.get() != nullptr && capture->window == this) {
        Point local;
        screen_to_view(capture.get(), point, &local);
        return send_view_button(capture.get(), button, ButtonAction::pressed, &local, modifiers);
    }
    ViewsAtPointIterator iterator(this, point);
    Point local;
    IntrusivePointer<View> rejected;
    while (true) {
        auto found = iterator.next(&local);
        rejected = {};
        if (found.get() == nullptr) {
            break;
        }
        set_mouse_capture_view(found.get());
        if (send_view_button(found.get(), button, ButtonAction::pressed, &local, modifiers)) {
            found = {};
            return true;
        }
        set_mouse_capture_view(nullptr);
        rejected = std::move(found);
    }
    if (button == MouseButton::left && has_flag(entry_style, WindowStyle::movable)) {
        auto const local_point = window_local_point(point);
        auto const band = has_flag(style, WindowStyle::titled) ? frame_insets.top : rect.height;
        if (local_point.x >= 0 && local_point.x < rect.width && local_point.y >= 0 && local_point.y < band) {
            dragging = true;
            drag_anchor = *point;
            return true;
        }
    }
    auto const inside = inside_window_rect(window_local_point(point));
    return inside;
}

void Window::set_default_button_view(View* view) {
    auto* const requested = view != nullptr && root_view->contains_view(view) ? view : nullptr;
    if (default_button_view.get() != requested) {
        default_button_view = IntrusivePointer<View>::retained(requested);
    }
}

void Window::replace_view(char const* identifier, RefObject* const* view, bool keep_identifier, bool keep_event_callback, bool keep_tooltip) {
    if (*view == nullptr) {
        return;
    }
    auto found = find_view(identifier);
    if (found.get() == nullptr) {
        return;
    }
    auto* replaced = found.get();
    if (auto* parent = replaced->parent_view; parent != nullptr) {
        auto* replacement = static_cast<View*>(*view);
        replacement->set_rect(&replaced->rect);
        replacement->set_attachment(replaced->attachment);
        auto const index = parent->index_of_child_view(replaced);
        {
            auto added = IntrusivePointer<View>::retained(static_cast<View*>(*view));
            parent->add_child_view(&added);
        }
        parent->swap_child_views(index, parent->index_of_child_view(static_cast<View*>(*view)));
        parent->remove_child_view(replaced);
        if (keep_identifier) {
            static_cast<GUIObject*>(*view)->set_identifier(identifier);
        }
        if (keep_event_callback) {
            if (auto callback = replaced->event_callback_reference(); callback.get() != nullptr) {
                static_cast<GUIObject*>(*view)->set_event_callback(callback);
            }
        }
        if (keep_tooltip) {
            static_cast<View*>(*view)->set_tooltip(replaced->tooltip);
        }
    }
}
}
