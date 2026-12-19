#include "engine/gui/gui_state.hpp"

#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_batch_registry.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_font_cache.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_object_event_callback.hpp"
#include "engine/gui/gui_parameters.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_sorting.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/gui/texture_glyph.hpp"
#include "engine/gui/window_event_callback.hpp"
#include "engine/gui/window_focus_state.hpp"
#include "engine/gui/window_list_snapshot.hpp"
#include "engine/gui/window_shadow.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/partial_texture.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/scalar_math.hpp"
#include "engine/system.hpp"
#include "engine/texture.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <ranges>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace engine::gui {
void GuiState::set_mouse_over_view(View* view, Point const* screen_point) {
    update_mouse_cursor(view, screen_point);
    if (mouse_over_view.get() == view) {
        return;
    }
    auto const held_view = IntrusivePointer<View>::retained(view);
    if (auto* exited = mouse_over_view.get(); exited != nullptr) {
        exited->mouse_exited();
        mouse_over_view.reset();
    }
    if (view == nullptr) {
        return;
    }
    auto* entered = view;
    if (mouse_over_view.get() != view) {
        mouse_over_view = ViewReference::retained(view);
        entered = mouse_over_view.get();
    }
    entered->mouse_entered();
}

GuiState::GuiState() = default;

GuiState::~GuiState() {
    head_mounted.reset();
    timer.reset();
    repaint_listeners.clear();
    animation_clients.clear();
    batch_registry.reset();
    window_shadows.clear();
    for (auto& cursor_image : std::views::reverse(cursor_images)) {
        cursor_image.image.reset();
    }
    skin.reset();
    renderer.reset();
    graphics.reset();
    released_textures.clear();
}

bool GuiState::has_dialog_window() const {
    for (auto const& reference : windows) {
        if (has_flag(reference->style, WindowStyle::modal)) {
            return true;
        }
    }
    return false;
}

namespace {
constexpr std::int32_t mouse_input_mode = 1;

constexpr std::int32_t first_controller_input_mode = 2;

constexpr std::int32_t CONTROLLER_INPUT_MODE_COUNT = 2;

constexpr auto tooltip_window_style = WindowStyle::tooltip | WindowStyle::topmost;

constexpr auto head_mounted_tooltip_window_style = WindowStyle::tooltip | WindowStyle::topmost | WindowStyle::hidden_from_pointer;

Window* event_window(GUIEvent const& event) {
    return static_cast<Window*>(event.source.get());
}

bool same_windows(WindowList const& first, WindowList const& second) {
    if (first.size() != second.size()) {
        return false;
    }
    for (std::size_t index = 0; index < first.size(); ++index) {
        if (first[index].get() != second[index].get()) {
            return false;
        }
    }
    return true;
}
}

void GuiState::release_captured_window(Window* window) {
    for (auto& captured : captured_windows) {
        if (captured.get() == window && captured.get() != nullptr) {
            captured.reset();
        }
    }
    repaint_request_storage = true;
}

namespace {
void process_scroll(GUIEvent const& event) {
    auto const& scroll = std::get<ScrollEventPayload>(event.payload);
    auto motion = scroll.motion;
    auto point = scroll.point;
    auto const depth = scroll.depth;
    auto snapshot = GuiState::instance()->window_list_snapshot();
    auto const& list = *snapshot.list;
    for (auto entry = list.end(); entry != list.begin();) {
        auto* window = (--entry)->get();
        if (!window->matches_depth(depth) || !window->shown || !window->active || !window->requests_repaint) {
            continue;
        }
        if (window->has_style(WindowStyle::input_filter) && window->fire_input_event(EventType::scroll, nullptr)) {
            return;
        }
        if (!window->contains_screen_point(point)) {
            continue;
        }
        window->dispatch_scroll(&motion, &point);
        return;
    }
}

void process_screen_changed() {
    auto snapshot = GuiState::instance()->window_list_snapshot();
    auto const& list = *snapshot.list;
    for (auto entry = list.end(); entry != list.begin();) {
        (--entry)->get()->constrain_to_screen();
    }
    auto const phase = tooltip_state().phase;
    if (phase == TooltipPhase::idle) {
        return;
    }
    if (auto* tooltip = GuiState::instance()->tooltip_window.get(); tooltip != nullptr && phase == TooltipPhase::shown) {
        tooltip->send_hide_event();
    }
    GuiState::instance()->tooltip_view = ViewReference{};
    tooltip_state().phase = TooltipPhase::idle;
}

bool process_character(GUIEvent const& event) {
    auto const character = std::get<EventArguments>(event.payload).first;
    if (auto* focus = GuiState::instance()->focus_view.get(); focus != nullptr) {
        if (focus->character_typed(character)) {
            return true;
        }
    }
    auto handled = false;
    auto filtered = false;
    {
        auto snapshot = GuiState::instance()->window_list_snapshot();
        auto const& list = *snapshot.list;
        for (auto entry = list.end(); entry != list.begin();) {
            auto* window = (--entry)->get();
            if (!window->requests_repaint || !window->shown || !window->active) {
                continue;
            }
            if (window->has_style(WindowStyle::input_filter) && window->fire_input_event(EventType::character, nullptr)) {
                filtered = true;
                break;
            }
            if (window->character_typed(character)) {
                handled = true;
                break;
            }
        }
    }
    if (!handled && character == 9) {
        if (is_key_pressed(KeyCode::shift)) {
            GuiState::instance()->focus_next_view(nullptr, false);
        } else {
            GuiState::instance()->focus_previous_view(nullptr, false);
        }
    }
    return handled || filtered;
}

bool process_key(GUIEvent const& event) {
    auto const& key_payload = std::get<KeyEventPayload>(event.payload);
    auto const key = key_payload.key;
    auto const scan_code = static_cast<std::uint8_t>(key_payload.scan_code);
    auto const action = key_payload.action;
    KeyInput const input = {.key = key, .scan_code = scan_code, .action = static_cast<std::int32_t>(action)};
    auto handled = false;
    auto filtered = false;
    if (auto* focus_object = GuiState::instance()->focus_view.get(); focus_object != nullptr) {
        auto focus = ViewReference::retained(focus_object);
        if (auto* window_object = focus_object->window; window_object != nullptr) {
            auto window = WindowReference::retained(window_object);
            if (window_object->requests_repaint) {
                if (window_object->has_style(WindowStyle::input_filter) && window_object->fire_input_event(EventType::key, &input)) {
                    filtered = true;
                } else {
                    handled = focus_object->key_down(key, scan_code, action);
                }
            }
        }
    }
    if (handled || filtered) {
        return true;
    }
    auto snapshot = GuiState::instance()->window_list_snapshot();
    auto const& list = *snapshot.list;
    for (auto entry = list.end(); entry != list.begin();) {
        auto* window = (--entry)->get();
        if (!window->requests_repaint || !window->shown || !window->active) {
            continue;
        }
        if (window->has_style(WindowStyle::input_filter) && window->fire_input_event(EventType::key, &input)) {
            return true;
        }
        if (window->key_down(key, scan_code, action)) {
            return true;
        }
    }
    return false;
}

void request_repaint_for_input_mode() {
    auto const mode = static_cast<std::int32_t>(mouse_mode_storage);
    if (static_cast<std::uint32_t>(mode - first_controller_input_mode) < CONTROLLER_INPUT_MODE_COUNT) {
        repaint_request_storage = true;
        return;
    }
    if (mode != mouse_input_mode) {
        return;
    }
    auto* renderer = Renderer::instance();
    if (renderer->get_cursor_hide_count() > 1) {
        return;
    }
    if (renderer->get_boolean(RendererBoolean::application_active)) {
        repaint_request_storage = true;
    }
}
}

bool GuiState::hover_window(Window* window, Point const& point) {
    if (!window->mouse_inside) {
        window->mouse_inside = true;
        window->fire_mouse_entered();
    }
    window->mouse_hovered = true;
    auto view = window->find_hover_view(&point);
    set_mouse_over_view(view.get(), &point);
    auto const over = view.get() != nullptr;
    if (window->active && !window->has_style(WindowStyle::tooltip)) {
        tooltip_position() = point;
        if (view.get() != tooltip_view.get()) {
            hide_tooltip();
            assign_view_reference(tooltip_view, view);
            view = ViewReference{};
            tooltip_state().phase = TooltipPhase::waiting;
        }
    }
    view = ViewReference{};
    if (window->has_style(WindowStyle::tooltip)) {
        hide_tooltip();
    }
    return over;
}

namespace {
void process_object_event(GUIEvent const& event) {
    auto* source = event.source.get();
    if (source == nullptr) {
        return;
    }
    auto* object = dynamic_cast<GUIObject*>(source);
    if (object == nullptr) {
        return;
    }
    auto const& arguments = std::get<EventArguments>(event.payload);
    ObjectEventData const data = {.first = event.first_parameter,
                                  .second = event.second_parameter,
                                  .argument = arguments.second,
                                  .type = static_cast<std::uint8_t>(arguments.first)};
    auto const callback = object->event_callback_reference();
    if (callback == nullptr || !static_cast<GUIObjectEventCallback*>(callback.get())->handle_object_event(object, &data)) {
        object->handle_object_event(&data);
    }
}

void process_window_event(GUIEvent const& event) {
    auto* window = event_window(event);
    if (window == nullptr) {
        return;
    }
    auto const callback = window->event_callback;
    if (callback == nullptr) {
        return;
    }
    auto const first = event.first_parameter;
    auto const second = event.second_parameter;
    auto const& arguments = std::get<EventArguments>(event.payload);
    auto const type = static_cast<WindowEvent>(static_cast<std::uint8_t>(arguments.first));
    static_cast<WindowEventCallback*>(callback.get())->handle_window_event(window, type, arguments.second, &first, &second);
}

void run_deferred_calls() {
    if (GuiState::instance()->deferred_calls.empty()) {
        return;
    }
    auto calls = GuiState::instance()->deferred_calls;
    GuiState::instance()->deferred_calls.clear();
    for (auto& call : calls) {
        call();
    }
}

void tick_animation_clients(std::int32_t now) {
    timers_changed_storage = false;
    for (auto const& client : GuiState::instance()->animation_clients) {
        client->fire(static_cast<std::uint32_t>(now));
        if (timers_changed_storage) {
            return;
        }
    }
}
}

void GuiState::update_animated_windows(std::int32_t now, std::int32_t last, bool any_animating) {
    auto const delta = static_cast<float>(static_cast<std::uint32_t>(now - last)) * 0.001f;
    auto snapshot = window_list_snapshot();
    auto const& list = *snapshot.list;
    if (head_mounted != nullptr) {
        for (auto const& entry : list) {
            if (entry->requests_repaint) {
                entry->update_zoom_animation(delta);
            }
        }
    }
    if (!any_animating) {
        return;
    }
    for (auto const& entry : list) {
        auto* window = entry.get();
        if (!window->requests_repaint || !window->is_animating()) {
            continue;
        }
        GUIEvent update(static_cast<std::int32_t>(EventType::window_update), window);
        update.payload = WindowUpdateEventPayload{.time = now, .delta = delta};
        send_event(update);
    }
}

void GuiState::show_tooltip() {
    auto const* text = tooltip_view->tooltip_text();
    if (text == nullptr || text->empty() || !tooltip_view->highlights_on_hover()) {
        hide_tooltip();
        return;
    }
    if (tooltip_window.get() == nullptr) {
        auto const style = head_mounted == nullptr ? tooltip_window_style : head_mounted_tooltip_window_style;
        tooltip_window.reset(create_window(&style).release_ownership());
    }
    auto const screen = screen_size_storage();
    tooltip_window->set_title(*text);
    auto* window = tooltip_window.get();
    auto const width = window->rect.width;
    auto const height = window->rect.height;
    auto const position = tooltip_position();
    auto const y = static_cast<float>(position.y);
    auto const scale = scale_factor();
    auto const below = static_cast<std::int32_t>(scale * 22.0f + y);
    auto const right_limit = std::max(screen.width - width - 1, 0);
    auto const x = position.x + width > screen.width ? right_limit : position.x;
    auto const above = static_cast<std::int32_t>(scale * -6.0f + y - static_cast<float>(height));
    auto const top = height + below > screen.height ? above : below;
    window->set_frame(x, top, width, height);
    tooltip_window->send_show_event();
}

void GuiState::update_tooltip(std::int32_t now, std::int32_t last) {
    if (tooltip_view.get() == nullptr) {
        return;
    }
    auto& tooltip = tooltip_state();
    if (tooltip.phase == TooltipPhase::due) {
        tooltip.phase = TooltipPhase::shown;
        show_tooltip();
        return;
    }
    if (tooltip.phase != TooltipPhase::waiting) {
        return;
    }
    tooltip.elapsed_milliseconds += static_cast<std::uint32_t>(now - last);
    if (tooltip.elapsed_milliseconds >= 1000) {
        tooltip.phase = TooltipPhase::due;
    }
}

namespace {
bool focus_chain_handles_navigation(NavigationEvent const* navigation, bool& filtered) {
    auto* focus_object = GuiState::instance()->focus_view.get();
    if (focus_object == nullptr) {
        return false;
    }
    auto focus = ViewReference::retained(focus_object);
    auto current = ViewReference::retained(focus_object->parent_view);
    while (current.get() != nullptr) {
        auto window = WindowReference::retained(current->window);
        if (window.get() != nullptr && window->requests_repaint) {
            if (window->has_style(WindowStyle::input_filter) && window->fire_input_event(EventType::navigation, navigation)) {
                filtered = true;
                return false;
            }
            if (current->navigate(navigation)) {
                return true;
            }
        }
        current = ViewReference::retained(current->parent_view);
    }
    return false;
}
}

bool GuiState::move_focus_by_navigation(void (GuiState::*move)(Window*, bool)) {
    auto focus = focus_view;
    (this->*move)(nullptr, true);
    return focus_view != focus;
}

namespace {
bool process_navigation(GUIEvent const& event) {
    ASSERT(std::holds_alternative<void const*>(event.second_parameter));
    auto const* navigation = static_cast<NavigationEvent const*>(std::get<void const*>(event.second_parameter));
    auto handled = false;
    auto filtered = false;
    if (auto* focus_object = GuiState::instance()->focus_view.get(); focus_object != nullptr) {
        auto focus = ViewReference::retained(focus_object);
        if (auto* window_object = focus_object->window; window_object != nullptr) {
            auto window = WindowReference::retained(window_object);
            if (window_object->requests_repaint) {
                if (window_object->has_style(WindowStyle::input_filter) && window_object->fire_input_event(EventType::navigation, navigation)) {
                    filtered = true;
                } else {
                    handled = focus_object->navigate(navigation);
                }
            }
        }
    }
    if (handled || filtered) {
        return true;
    }
    if (focus_chain_handles_navigation(navigation, filtered) || filtered) {
        return true;
    }
    {
        auto snapshot = GuiState::instance()->window_list_snapshot();
        auto const& list = *snapshot.list;
        for (auto entry = list.end(); entry != list.begin();) {
            auto* window = (--entry)->get();
            if (!window->requests_repaint || !window->shown || !window->active) {
                continue;
            }
            if (window->has_style(WindowStyle::input_filter) && window->fire_input_event(EventType::navigation, navigation)) {
                return true;
            }
            if (window->navigate(navigation)) {
                return true;
            }
        }
    }
    switch (navigation->command) {
    case NavigationCommand::up:
    case NavigationCommand::left:
        if (navigation->pressed != NavigationPressState::pressed) {
            return false;
        }
        return GuiState::instance()->move_focus_by_navigation(&GuiState::focus_next_view);
    case NavigationCommand::down:
    case NavigationCommand::right:
        if (navigation->pressed != NavigationPressState::pressed) {
            return false;
        }
        return GuiState::instance()->move_focus_by_navigation(&GuiState::focus_previous_view);
    case NavigationCommand::stick_step: {
        if (navigation->pressed == NavigationPressState::released) {
            return false;
        }
        auto const angle = degrees(wrap_radians(static_cast<double>(navigation->angle), false));
        if (angle >= 45.0 && angle < 225.0) {
            return GuiState::instance()->move_focus_by_navigation(&GuiState::focus_previous_view);
        }
        return GuiState::instance()->move_focus_by_navigation(&GuiState::focus_next_view);
    }
    default:
        return false;
    }
}

void process_gesture(GUIEvent const& event) {
    auto const& gesture_payload = std::get<GestureEventPayload>(event.payload);
    auto const gesture = static_cast<std::uint8_t>(gesture_payload.gesture);
    auto point = gesture_payload.point;
    auto const depth = gesture_payload.depth;
    auto const amount = gesture_payload.amount;
    auto snapshot = GuiState::instance()->window_list_snapshot();
    auto const& list = *snapshot.list;
    for (auto entry = list.end(); entry != list.begin();) {
        auto* window = (--entry)->get();
        if (!window->matches_depth(depth) || !window->shown || !window->active || !window->requests_repaint) {
            continue;
        }
        if (window->has_style(WindowStyle::input_filter) && window->fire_input_event(EventType::gesture, nullptr)) {
            return;
        }
        if (!window->contains_screen_point(point)) {
            continue;
        }
        if (window->dispatch_gesture(gesture, &point, amount)) {
            return;
        }
    }
}
}

void GuiState::process_activate_window(GUIEvent const& event) {
    auto window = WindowReference::retained(event_window(event));
    auto const style = window->style;
    auto before = window_list_snapshot();
    auto const count = static_cast<std::int32_t>(windows.size());
    auto changed = false;
    for (std::int32_t index = 0; index < count; ++index) {
        if (windows[index].get() != window.get()) {
            continue;
        }
        if (index + 1 != count) {
            for (auto position = index; position < count - 1; ++position) {
                windows[position] = windows[position + 1];
            }
            assign_window_reference(windows[count - 1], window);
            changed = true;
        }
        break;
    }
    sort_windows_by_layer();
    auto after = window_list_snapshot();
    for (auto const& entry : *after.list) {
        auto* other = entry.get();
        if (!other->requests_repaint) {
            continue;
        }
        if (other == window.get()) {
            if (other->active) {
                continue;
            }
        } else {
            if (has_flag(style, WindowStyle::topmost) || !other->active) {
                continue;
            }
            if (other->has_style(WindowStyle::always_active) && !has_flag(style, WindowStyle::modal)) {
                continue;
            }
        }
        other->set_active(other == window.get());
        changed = true;
    }
    if (changed || !same_windows(*before.list, *after.list)) {
        repaint_request_storage = true;
    }
}

void GuiState::process_show_window(GUIEvent const& event) {
    auto window = WindowReference::retained(event_window(event));
    auto& windows = this->windows;
    auto const* first = windows.data();
    auto const found = std::find_if(windows.begin(), windows.end(), [&](WindowReference const& entry) { return entry.get() == window.get(); });
    if (found == windows.end()) {
        ASSERT(windows.size() < INT32_MAX - 1);
        if (window->has_style(WindowStyle::base_window)) {
            insert_window(&windows, first, window);
        } else {
            windows.push_back(window);
        }
        window->set_requests_repaint(true);
    }
    window->set_visible(true);
    if (!window->has_style(WindowStyle::without_default_focus)) {
        window->focus_default_view();
    }
    window->invalidate(true, nullptr);
    auto const style = window->style;
    if (!has_flag(style, WindowStyle::base_window)) {
        window->bring_to_front();
    } else if (has_flag(style, WindowStyle::always_active) && window->shown) {
        auto const blocked = std::any_of(this->windows.begin(), this->windows.end(), [&](WindowReference const& entry) {
            return entry.get() != window.get() && entry->has_style(WindowStyle::modal);
        });
        if (!blocked) {
            window->set_active(true);
        }
    }
    repaint_request_storage = true;
}

void GuiState::process_hide_window(GUIEvent const& event) {
    auto window = WindowReference::retained(event_window(event));
    if (focus_view != nullptr && focus_view->window == window.get()) {
        set_focus_view(nullptr, FocusReason::pointer);
    }
    auto const& current = GuiState::instance()->windows;
    if (std::any_of(current.begin(), current.end(), [&](WindowReference const& entry) { return entry.get() == window.get(); })) {
        window->set_visible(false);
    }
    auto activated = false;
    for (auto entry = windows.end(); entry != windows.begin();) {
        auto* other = (--entry)->get();
        if (other == window.get() || !other->shown || !other->has_style(WindowStyle::modal)) {
            continue;
        }
        other->set_active(true);
        activated = true;
        break;
    }
    if (!activated) {
        auto snapshot = window_list_snapshot();
        auto const& list = *snapshot.list;
        auto activated_first = false;
        for (auto entry = list.end(); entry != list.begin();) {
            auto* other = (--entry)->get();
            if (other == window.get() || !other->shown) {
                continue;
            }
            auto style = other->style;
            if (has_flag(style, WindowStyle::tooltip)) {
                continue;
            }
            if (!activated_first) {
                other->set_active(true);
                style = other->style;
            }
            activated_first = true;
            if (has_flag(style, WindowStyle::always_active)) {
                other->set_active(true);
            }
        }
    }
    release_captured_window( window.get());
}

void GuiState::process_close_window(GUIEvent const& event) {
    auto* source = event_window(event);
    if (source == nullptr) {
        release_captured_window( nullptr);
        return;
    }
    auto window = WindowReference::retained(source);
    if (auto* tooltip = tooltip_view.get(); tooltip != nullptr && tooltip->window == window.get()) {
        hide_tooltip();
    }
    auto& windows = this->windows;
    auto const found = std::find_if(windows.begin(), windows.end(), [&](WindowReference const& entry) { return entry.get() == window.get(); });
    if (found != GuiState::instance()->windows.end()) {
        window->set_requests_repaint(false);
        auto position = found;
        for (auto next = found + 1; next != windows.end(); ++next) {
            std::swap(*position, *next);
            position = next;
        }
        windows.erase(position, windows.end());
    }
    release_captured_window( window.get());
}

void GuiState::process_release_mouse_capture() {
    for (auto& captured : captured_windows) {
        auto* window = captured.get();
        if (window == nullptr) {
            continue;
        }
        auto retained = WindowReference::retained(window);
        window->reset_mouse_state();
        captured = WindowReference{};
    }
}

void GuiState::process_mouse_move(GUIEvent const& event) {
    request_repaint_for_input_mode();
    auto const& mouse_move = std::get<MouseMoveEventPayload>(event.payload);
    auto point = mouse_move.point;
    auto const depth = mouse_move.depth;
    auto snapshot = window_list_snapshot();
    auto const& list = *snapshot.list;
    if (!list.empty()) {
        for (auto const& entry : list) {
            entry->mouse_hovered = false;
        }
        for (auto entry = list.end(); entry != list.begin();) {
            auto* window = (--entry)->get();
            if (!window->requests_repaint || !window->shown || !window->active || !window->has_style(WindowStyle::input_filter)) {
                continue;
            }
            if (window->fire_input_event(EventType::mouse_move, nullptr)) {
                return;
            }
        }
    }
    auto over = false;
    auto hit = false;
    auto const captured = std::find_if(captured_windows.begin(), captured_windows.end(),
                                       [](WindowReference const& entry) { return entry.get() != nullptr; });
    if (captured != captured_windows.end()) {
        auto view = captured->get()->find_hover_view(&point);
        set_mouse_over_view(view.get(), &point);
        over = view.get() != nullptr;
        hit = true;
    } else {
        auto blocked = false;
        for (auto entry = list.end(); entry != list.begin();) {
            auto* window = (--entry)->get();
            if (!window->requests_repaint || !window->shown) {
                continue;
            }
            if (blocked && !window->has_style(WindowStyle::reachable_under_modal)) {
                continue;
            }
            if (window->matches_depth(depth) && window->contains_screen_point(point)) {
                over = hover_window( window, point);
                hit = true;
                break;
            }
            if (window->active) {
                blocked = blocked || window->has_style(WindowStyle::modal);
            }
        }
    }
    for (auto const& entry : list) {
        auto* window = entry.get();
        if (window->requests_repaint && window->mouse_inside && !window->mouse_hovered) {
            window->mouse_inside = false;
            window->fire_mouse_exited();
        }
    }
    if (!hit) {
        hide_tooltip();
    }
    if (over) {
        return;
    }
    if (GuiState::instance()->locked_cursor == nullptr && wait_cursor_depth == 0) {
        mouse_cursor_shape() = SystemCursorType::arrow;
        Renderer::instance()->set_cursor(nullptr);
    }
    if (auto* exited = GuiState::instance()->mouse_over_view.get(); exited != nullptr) {
        exited->mouse_exited();
        GuiState::instance()->mouse_over_view.reset();
    }
}

bool GuiState::process_mouse_button(GUIEvent const& event) {
    WindowReference target;
    auto const& mouse_button = std::get<MouseButtonEventPayload>(event.payload);
    auto const button = mouse_button.button;
    auto const button_state = mouse_button.state;
    auto point = mouse_button.point;
    auto const depth = mouse_button.depth;
    PointerInput input = {.point = point, .button = button};
    auto result = false;
    if (button_state == ButtonAction::pressed || button_state == ButtonAction::double_clicked) {
        input.pressed = true;
        result = press_window_at( target, input, button, depth);
    } else if (button_state == ButtonAction::released) {
        input.pressed = false;
        result = release_window_at( target, input, button, depth);
    }
    if (target.get() != nullptr) {
        ViewReference capture;
        auto mismatch = true;
        if (auto* current = GuiState::instance(); current != nullptr) {
            if (auto* view = current->mouse_capture_view.get(); view != nullptr) {
                capture = ViewReference::retained(view);
                mismatch = view->window != target.get();
            }
        }
        result = target->mouse_button(button, button_state, &point);
        if (result && !mismatch) {
            update_mouse_cursor(capture.get(), &point);
        }
        target = WindowReference{};
    }
    if (auto* tooltip = tooltip_view.get(); tooltip != nullptr && !tooltip->highlights_on_hover()) {
        hide_tooltip();
    }
    return result;
}

void GuiState::process_timer(GUIEvent const& event) {
    auto const now = std::get<EventArguments>(event.payload).first;
    auto const last = static_cast<std::int32_t>(start_milliseconds_storage);
    run_deferred_calls();
    tick_animation_clients(now);
    auto any_animating = false;
    for (auto const& entry : GuiState::instance()->windows) {
        if (entry.get() != nullptr && entry->is_animating()) {
            any_animating = true;
            break;
        }
    }
    if (any_animating || head_mounted != nullptr) {
        update_animated_windows( now, last, any_animating);
    }
    update_tooltip( now, last);
    start_milliseconds_storage = static_cast<std::uint32_t>(now);
}

WindowListSnapshot GuiState::window_list_snapshot() {
    WindowListSnapshot snapshot;
    if (window_list_pool.empty()) {
        snapshot.list = std::make_unique<WindowList>();
    } else {
        snapshot.list = std::move(window_list_pool.back());
        window_list_pool.pop_back();
    }
    *snapshot.list = windows;
    return snapshot;
}

void GuiState::hide_tooltip() {
    auto const phase = tooltip_state().phase;
    if (phase == TooltipPhase::idle) {
        return;
    }
    if (auto* tooltip = tooltip_window.get(); tooltip != nullptr && phase == TooltipPhase::shown) {
        dispatch_window_state_event(EventType::hide_window, tooltip);
    }
    tooltip_view = ViewReference{};
    tooltip_state().phase = TooltipPhase::idle;
}

bool GuiState::send_event(GUIEvent const& event) {
    GUIEvent const copy = event;
    auto const handled = process_event(copy);
    notify_repaint_listeners();
    return handled;
}

bool GuiState::process_event(GUIEvent const& event) {
    switch (static_cast<EventType>(event.type)) {
    case EventType::activate_window:
        process_activate_window(event);
        return false;
    case EventType::show_window:
        process_show_window(event);
        return false;
    case EventType::hide_window:
        process_hide_window(event);
        return false;
    case EventType::close_window:
        process_close_window(event);
        return false;
    case EventType::release_mouse_capture:
        process_release_mouse_capture();
        return false;
    case EventType::scroll:
        process_scroll(event);
        return false;
    case EventType::screen_changed:
        process_screen_changed();
        return false;
    case EventType::character:
        return process_character(event);
    case EventType::key:
        return process_key(event);
    case EventType::mouse_move:
        process_mouse_move(event);
        return false;
    case EventType::mouse_button:
        return process_mouse_button(event);
    case EventType::object:
        process_object_event(event);
        return false;
    case EventType::window:
        process_window_event(event);
        return false;
    case EventType::timer:
        process_timer(event);
        return false;
    case EventType::window_update: {
        auto const& update = std::get<WindowUpdateEventPayload>(event.payload);
        event_window(event)->update(update.time, update.delta);
        return false;
    }
    case EventType::navigation:
        return process_navigation(event);
    case EventType::gesture:
        process_gesture(event);
        return false;
    }
    return false;
}

IntrusivePointer<Font> GuiState::load_cached_font(FilePath const& path, std::int32_t pixel_size, bool antialiasing, bool no_lcd_smooth) {
    auto const font_smoothing = gui_parameters().font_smoothing;
    return cached_font(font_cache, path, pixel_size, antialiasing, no_lcd_smooth, font_smoothing);
}

bool GuiState::load_skin(GuiParameters const* parameters) {
    JobState job;
    skin = std::make_unique<Skin>();
    auto const loaded = skin->load(job, *parameters, parameters->skin_variant);
    if (!loaded) {
        skin->reset();
        return loaded;
    }
    for (auto* window : registered_windows) {
        window->reapply_skin(skin.get());
    }
    return loaded;
}

GuiState*& GuiState::instance() {
    static GuiState* state = nullptr;
    return state;
}

std::unique_ptr<GuiState>& GuiState::owned_instance() {
    static std::unique_ptr<GuiState> state;
    return state;
}

void GuiState::dispatch_window_state_event(EventType type, Window* window) {
    GUIEvent const event(static_cast<std::int32_t>(type), window);
    process_event(event);
    notify_repaint_listeners();
}

namespace {
struct CursorSource {
    FilePath path;
    Point hotspot;
};
}

void GuiState::draw_cursor(GuiRenderer* gui_renderer, CursorShape shape, Vector2<float> const* position, float depth) {
    auto& cursor = cursor_images[static_cast<std::uint32_t>(shape)];
    if (cursor.image == nullptr) {
        CursorSource source;
        auto const assign = [&](FilePath decoded, Point hotspot) {
            source.path.assign_moved(decoded);
            source.hotspot = hotspot;
        };
        switch (shape) {
        case CursorShape::hand:
            assign(engine::FilePath("base:data/cursors/hand_white.png"), {.x = 5, .y = 2});
            break;
        case CursorShape::resize_horizontal:
            assign(engine::FilePath("base:data/cursors/resize_horz.png"), {.x = 15, .y = 15});
            break;
        case CursorShape::resize_vertical:
            assign(engine::FilePath("base:data/cursors/resize_vert.png"), {.x = 15, .y = 15});
            break;
        case CursorShape::resize_northeast_southwest:
            assign(engine::FilePath("base:data/cursors/resize_nesw.png"), {.x = 15, .y = 15});
            break;
        case CursorShape::resize_northwest_southeast:
            assign(engine::FilePath("base:data/cursors/resize_nwse.png"), {.x = 15, .y = 15});
            break;
        case CursorShape::virtual_reality_dot:
            assign(engine::FilePath("base:data/cursors/vr_dot.png"), {.x = 7, .y = 7});
            break;
        default:
            assign(engine::FilePath("base:data/textures/tools/arrow.png"), {.x = 0, .y = 0});
            break;
        }
        JobState job;
        auto bitmap = load_bitmap(job, source.path);
        if (bitmap.get() != nullptr) {
            bitmap->flip_vertical();
            cursor.image = std::make_unique<WindowFocusState>();
            cursor.image->rebuild(bitmap->pixels.get(), bitmap->size.width, bitmap->size.height, true, true);
            cursor.hotspot = source.hotspot;
        }
    }
    if (cursor.image == nullptr) {
        return;
    }
    auto const x = position->x;
    if (!(x >= 0.0f)) {
        return;
    }
    auto const y = position->y;
    if (!(y >= 0.0f)) {
        return;
    }
    auto const& screen = screen_size_storage();
    if (!(x < static_cast<float>(screen.width))) {
        return;
    }
    if (!(y < static_cast<float>(screen.height))) {
        return;
    }
    auto const scale = scale_factor();
    Vector3<float> const cursor_position = {
        .x = x - static_cast<float>(cursor.hotspot.x) * scale, .y = y - static_cast<float>(cursor.hotspot.y) * scale, .z = depth};
    auto const draws_overlay = gui_renderer->head_mounted_view;
    auto const overlay_requested = gui_renderer->overlay_requested;
    gui_renderer->draw_tile_bitmap(cursor.image.get(), &cursor_position, true, 0xff, scale);
    if (!draws_overlay || !overlay_requested) {
        return;
    }
    gui_renderer->set_overlay_pass(true);
    gui_renderer->draw_tile_bitmap(cursor.image.get(), &cursor_position, true, 0x39, scale);
    gui_renderer->set_overlay_pass(false);
}

void GuiState::render(RendererContext* context, GuiRenderParameters const* parameters, bool overlay) {
    auto* gui_renderer = renderer.get();
    if (gui_renderer == nullptr) {
        return;
    }
    gui_parameters().apply_layout(&parameters->layout, &parameters->viewport);
    repaint_request_storage = false;
    gui_renderer->begin(context, &gui_parameters(), parameters, overlay);
    gui_renderer->scale = {.x = parameters->layout.scale_x, .y = parameters->layout.scale_y};
    if (auto* canvas = graphics.get(); canvas != nullptr) {
        draw_windows(gui_renderer, canvas, parameters);
    }
    gui_renderer->end();
}

void GuiState::draw_window_item(GuiRenderer* gui_renderer, Graphics* canvas, Window* window) {
    canvas->reset();
    auto const x = window->rect.x;
    if (window->rect.width + x < 1) {
        return;
    }
    auto const y = window->rect.y;
    auto const& screen = screen_size_storage();
    if (!(x < screen.width && window->rect.height + y >= 1 && y < screen.height)) {
        return;
    }
    Point const origin = {.x = x, .y = y};
    canvas->push_translation(&origin);
    auto const head_mounted_view = gui_renderer->head_mounted_view;
    auto const overlay = gui_renderer->overlay_requested;
    canvas->alpha = static_cast<std::uint8_t>(round_to_integer(window->opacity() * 255.0f));
    window->draw(gui_renderer, canvas);
    if (head_mounted_view && overlay) {
        canvas->alpha = static_cast<std::uint8_t>(round_to_integer(window->opacity() * 57.0f));
        gui_renderer->set_overlay_pass(true);
        window->draw(gui_renderer, canvas);
        gui_renderer->set_overlay_pass(false);
    }
    canvas->pop_translation();
}

namespace {
constexpr TextureFlag texture_pool_flag = TextureFlag::srgb;
}

CountedPartialTexture GuiState::acquire_partial_texture(std::uint32_t const* pixels, std::int32_t stride, std::int32_t width, std::int32_t height,
                                                        std::uint8_t filter, TextureFlag* flags) {
    CountedPartialTexture result;
    *flags |= texture_pool_flag;
    auto& pool = released_textures;
    for (auto cursor = pool.begin(); cursor != pool.end(); ++cursor) {
        auto* const candidate = cursor->get();
        auto const* const candidate_texture = candidate->texture.get();
        if (candidate_texture->size.width != width || candidate_texture->size.height != height) {
            continue;
        }
        if (static_cast<std::uint8_t>(candidate_texture->format) != filter || *flags != candidate_texture->flags) {
            continue;
        }
        result = std::move(*cursor);
        if (pixels != nullptr) {
            candidate->update_from_memory(pixels, stride, 0, 0, width, height, false);
        } else {
            candidate->clear();
        }
        pool.erase(cursor);
        return result;
    }
    BitmapSize const size{.width = width, .height = height};
    auto creation_flags = *flags;
    auto const blank_texture = create_blank_texture(&size, PixelFormat::rgba8, &creation_flags);
    result = create_counted_partial_texture(blank_texture);
    auto* const created = result.get();
    if (pixels != nullptr) {
        created->update_from_memory(pixels, stride, 0, 0, width, height, false);
    } else {
        created->clear();
    }
    return result;
}

bool GuiState::send_navigation_event(NavigationEvent* navigation) {
    GUIEvent event(static_cast<std::int32_t>(EventType::navigation));
    event.second_parameter = static_cast<void const*>(navigation);
    return send_event(event);
}

bool GuiState::pointer_hit_for_screen(std::int32_t x, std::int32_t y, GuiLayout* hit) {
    auto& accumulated = accumulated_pointer();
    accumulated.x = accumulated.x - std::floor(accumulated.x) + static_cast<float>(x);
    accumulated.y = accumulated.y - std::floor(accumulated.y) + static_cast<float>(y);
    if (head_mounted == nullptr) {
        auto const& viewport = viewport_storage();
        auto const& screen = screen_size_storage();
        auto horizontal = 1.0f;
        if (viewport.width >= 1) {
            horizontal = static_cast<float>(screen.width) / static_cast<float>(viewport.width);
        }
        auto vertical = 1.0f;
        if (viewport.height >= 1) {
            vertical = static_cast<float>(screen.height) / static_cast<float>(viewport.height);
        }
        auto const scaled_x = horizontal * static_cast<float>(x - viewport.x);
        auto const scaled_y = vertical * static_cast<float>(y - viewport.y);
        hit->size = {.width = static_cast<std::int32_t>(scaled_x), .height = static_cast<std::int32_t>(scaled_y)};
        hit->scale_x = static_cast<float>(static_cast<std::int32_t>(scaled_x));
        hit->scale_y = static_cast<float>(static_cast<std::int32_t>(scaled_y));
        hit->depth = 0.0f;
        return true;
    }
    if (head_mounted->active != HeadMountedPointerMode::mouse) {
        if (head_mounted->active == HeadMountedPointerMode::controller) {
            head_mounted->primary_pressed = false;
            head_mounted->secondary_pressed = false;
            head_mounted->controller_first_value = 0;
            head_mounted->controller_first_flag = false;
            head_mounted->controller_second_value = 0;
            head_mounted->controller_second_flag = false;
        }
        head_mounted->active = HeadMountedPointerMode::mouse;
        head_mounted->pending_layout_valid = false;
    }
    head_mounted->activity_milliseconds = static_cast<std::uint32_t>(System::milliseconds());
    auto const* current = head_mounted.get();
    if (!current->pending_layout_valid) {
        return false;
    }
    *hit = current->pending_layout;
    return true;
}

bool GuiState::send_pointer_button_event(MouseButton button, ButtonAction button_state, GuiLayout const* hit) {
    GUIEvent event(static_cast<std::int32_t>(EventType::mouse_button), nullptr);
    event.payload = MouseButtonEventPayload{
        .button = button, .state = button_state, .point = {.x = hit->size.width, .y = hit->size.height}, .depth = hit->depth};
    return send_event(event);
}

bool GuiState::send_scroll_event(WheelMotion const* motion, GuiLayout const* hit) {
    GUIEvent event(static_cast<std::int32_t>(EventType::scroll), nullptr);
    auto const scale = scale_factor();
    event.payload = ScrollEventPayload{.point = {.x = hit->size.width, .y = hit->size.height},
                                       .motion = {.delta = {.x = motion->delta.x * scale, .y = motion->delta.y * scale}, .flipped = motion->flipped},
                                       .depth = hit->depth};
    return send_event(event);
}

bool GuiState::send_mouse_wheel_event(WheelMotion const* motion, Point const* position) {
    GuiLayout hit;
    if (!pointer_hit_for_screen(position->x, position->y, &hit)) {
        return false;
    }
    return send_scroll_event(motion, &hit);
}

bool GuiState::send_gesture_event(std::int32_t type, GestureMotion const* motion) {
    GuiLayout hit;
    if (!pointer_hit_for_screen(motion->position.x, motion->position.y, &hit)) {
        return false;
    }
    GUIEvent event(static_cast<std::int32_t>(EventType::gesture), nullptr);
    event.payload = GestureEventPayload{.gesture = type, .point = {.x = hit.size.width, .y = hit.size.height}, .depth = hit.depth, .amount = motion->delta};
    return send_event(event);
}

void GuiState::apply_layout(GuiLayout const* new_layout) {
    layout = *new_layout;
    GUIEvent event(static_cast<std::int32_t>(EventType::mouse_move), nullptr);
    event.payload =
        MouseMoveEventPayload{.point = {.x = new_layout->size.width, .y = new_layout->size.height}, .depth = new_layout->depth};
    send_event(event);
}
}
