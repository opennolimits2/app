#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_view.hpp"

#include "engine/allege.hpp"
#include "engine/bitmap.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_object_event_callback.hpp"
#include "engine/gui/gui_object_iterator_callback.hpp"
#include "engine/gui/gui_rect_element_object.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/gui_window_draw.hpp"
#include "engine/gui/scroll_view.hpp"
#include "engine/gui/view_iterator_callback.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/localization.hpp"
#include "engine/material_shader.hpp"
#include "engine/wide_text.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

namespace engine::gui {
IntrusivePointer<Window> View::retained_live_window() const {
    if (window == nullptr) {
        return {};
    }
    auto retained = IntrusivePointer<Window>::retained(window);
    if (!window->requests_repaint) {
        return {};
    }
    return retained;
}

void View::scroll_rect_visible(Rect const* area) {
    if (parent_view == nullptr) {
        return;
    }
    auto* const scroll = parent_view->as_scroll_view();
    if (scroll == nullptr) {
        return;
    }
    Rect visible;
    if (!visible_rect(&visible)) {
        return;
    }
    Point target = scroll->scroll_position;
    if (area->width < visible.width) {
        if (visible.x > area->x) {
            target.x = area->x;
        } else if (visible.width + visible.x < area->width + area->x) {
            target.x = area->width + area->x - visible.width;
        }
    } else if (area->x > visible.x) {
        target.x = area->x;
    } else if (area->width + area->x < visible.width + visible.x) {
        target.x = area->width + area->x - visible.width;
    }
    if (area->height < visible.height) {
        if (visible.y > area->y) {
            target.y = area->y;
        } else if (visible.height + visible.y < area->height + area->y) {
            target.y = area->height + area->y - visible.height;
        }
    } else if (area->y > visible.y) {
        target.y = area->y;
    } else if (area->height + area->y < visible.height + visible.y) {
        target.y = area->height + area->y - visible.height;
    }
    scroll->scroll_to(&target);
}

void View::focus_invalid() {
    if (is_shown() && accepts_focus()) {
        set_focused(true);
    }
}

bool View::parent_scroll_position(Point* position) const {
    if (parent_view != nullptr) {
        if (auto* scroll = parent_view->as_scroll_view(); scroll != nullptr) {
            *position = scroll->scroll_position;
            return true;
        }
    }
    *position = {};
    return false;
}

void View::scroll_parent_to(Point const* position) {
    if (parent_view == nullptr) {
        return;
    }
    auto* scroll = parent_view->as_scroll_view();
    if (scroll == nullptr) {
        return;
    }
    scroll->scroll_to(position);
}

void View::discard_removed_cell(std::vector<IntrusivePointer<View>>& cells, std::size_t index) {
    if (cells[index] == nullptr) {
        return;
    }
    remove_child_view(cells[index].get());
    cells[index].reset();
}

void View::place_at_preferred_size(Rect const* requested) {
    Rect placed{
        .x = requested->x,
        .y = requested->y,
        .width = preferred_size.width,
        .height = preferred_size.height,
    };
    View::set_rect(&placed);
}

void View::place_with_size(Size extent) {
    set_preferred_size(extent.width, extent.height);
    Rect placed{
        .x = rect.x,
        .y = rect.y,
        .width = extent.width,
        .height = extent.height,
    };
    set_rect(&placed);
}

bool View::refreshes_on_hover(std::uint32_t flags) {
    return (flags & static_cast<std::uint32_t>(ViewFlag::refreshes_on_hover)) != 0;
}

Rect View::element_area(Rect const& view_area, GUIRectElementObject const& element) {
    return {
        .x = view_area.x + element.rect.x,
        .y = view_area.y + element.rect.y,
        .width = element.rect.width,
        .height = element.rect.height,
    };
}

namespace {
std::uint32_t flag_bit(ViewFlag flag) {
    return static_cast<std::uint32_t>(flag);
}

bool has_flag(std::uint32_t flags, ViewFlag flag) {
    return (flags & flag_bit(flag)) != 0;
}
}

Size View::clamped_client_size() const {
    return {
        .width = std::max(rect.width - (insets.left + insets.right), 0),
        .height = std::max(rect.height - (insets.top + insets.bottom), 0),
    };
}

bool View::attach(Rect& area, std::int32_t client_width, std::int32_t client_height) {
    if (attachment.left) {
        area.x = attachment.left_margin;
        if (attachment.right) {
            area.width = client_width - (area.x + attachment.right_margin);
        }
        horizontal_layout_pending = false;
    } else if (attachment.right) {
        area.x = client_width - (area.width + attachment.right_margin);
        horizontal_layout_pending = false;
    }
    if (attachment.top) {
        area.y = attachment.top_margin;
        if (attachment.bottom) {
            area.height = client_height - (area.y + attachment.bottom_margin);
        }
        vertical_layout_pending = false;
    } else if (attachment.bottom) {
        area.y = client_height - (area.height + attachment.bottom_margin);
        vertical_layout_pending = false;
    }
    return attachment.left || attachment.right || attachment.top || attachment.bottom;
}

void View::add_child(View* child) {
    auto const reference = IntrusivePointer<View>::retained(child);
    add_child_view(&reference);
}

void View::fire_simple_event(ViewEvent event, std::int32_t argument) {
    Variant first;
    Variant second;
    fire_event(event, argument, first, second);
}

void View::fire_mouse_event(ViewEvent event, MouseButton button, Point point) {
    Variant const first = point.x;
    Variant const second = point.y;
    fire_event(event, static_cast<std::int32_t>(button), first, second);
}

void View::invalidate_on_change() {
    if (repaints_on_change) {
        View::invalidate(nullptr, nullptr);
    }
}

void View::convert_wide_to_narrow() {
    stored_string_value = utf8_from_wide(stored_wide_string_value);
}

void View::notify_preferred_size_changed() {
    if (parent_view != nullptr) {
        parent_view->child_preferred_size_changed(this);
    }
}

bool View::is_in_state(std::int32_t state) const {
    switch (static_cast<State>(state)) {
    case State::enabled: {
        auto const current_flags = flags;
        auto const enabled = is_enabled();
        if (has_flag(current_flags, ViewFlag::enabled_when_active) && enabled) {
            return is_application_active();
        }
        return !has_flag(current_flags, ViewFlag::enabled_when_active) && enabled;
    }
    case State::disabled: {
        auto const current_flags = flags;
        auto enabled = is_enabled();
        if (has_flag(current_flags, ViewFlag::enabled_when_active)) {
            if (!enabled) {
                return true;
            }
            enabled = is_application_active();
        }
        return !enabled;
    }
    case State::pressed:
        return GUIObject::is_in_state(state);
    case State::selected:
        return boolean_value();
    case State::focused:
        return focus_view() == this;
    case State::default_button: {
        if (!is_default_button_candidate()) {
            return false;
        }
        auto const current_default = window->default_view();
        return current_default.get() == this;
    }
    case State::mouse_over:
        return has_flag(flags, ViewFlag::mouse_over);
    default:
        return GUIObject::is_in_state(state);
    }
}

std::string& View::string_value() {
    if (string_value_source == StringValueSource::wide) {
        convert_wide_to_narrow();
        string_value_source = StringValueSource::both;
    }
    return stored_string_value;
}

std::wstring& View::wide_string_value() {
    if (string_value_source == StringValueSource::narrow) {
        assign_wide_from_utf8(stored_wide_string_value, stored_string_value.c_str());
        string_value_source = StringValueSource::both;
    }
    return stored_wide_string_value;
}

std::string& View::string_value_for_writing() {
    if (string_value_source == StringValueSource::wide) {
        convert_wide_to_narrow();
    }
    string_value_source = StringValueSource::narrow;
    return stored_string_value;
}

std::wstring& View::wide_string_value_for_writing() {
    if (string_value_source == StringValueSource::narrow) {
        assign_wide_from_utf8(stored_wide_string_value, stored_string_value.c_str());
    }
    string_value_source = StringValueSource::wide;
    return stored_wide_string_value;
}

bool View::set_string_value(char const* new_value) {
    if (string_value_source == StringValueSource::wide) {
        convert_wide_to_narrow();
        string_value_source = StringValueSource::both;
    }
    if (stored_string_value == new_value) {
        return false;
    }
    string_value_source = StringValueSource::narrow;
    stored_string_value.assign(new_value);
    return true;
}

void View::set_string_value_checked(char const* new_value) {
    if (!set_string_value(new_value)) {
        return;
    }
    if (stored_string_value.size() >= 0x7fffffff) {
        Tools::intern_error("String too long");
    }
    string_value_changed();
}

void View::string_value_changed() {
    invalidate_on_change();
    fire_simple_event(ViewEvent::string_value_changed, 0);
}

void View::set_text(char const* new_text) {
    if (!GUIObject::set_text(new_text)) {
        return;
    }
    invalidate_on_change();
    fire_simple_event(ViewEvent::text_changed, 0);
    text_changed();
}

void View::set_text_string(std::string const& new_text) {
    if (!GUIObject::set_text(new_text.c_str())) {
        return;
    }
    invalidate_on_change();
    fire_simple_event(ViewEvent::text_changed, 0);
    text_changed();
}

void View::set_tooltip(std::string const& new_tooltip) {
    tooltip = new_tooltip;
}

void View::set_disabled_message(char const* message) {
    disabled_message.assign(message);
}

void View::format_shortcut_keys_into_tooltip() {
    format_shortcut_keys(&tooltip);
}

void View::swap_tooltip(std::string& other) {
    tooltip.swap(other);
}

void View::fire_event(ViewEvent type, std::int32_t argument, Variant const& first, Variant const& second) {
    if (event_callback == nullptr || window == nullptr) {
        return;
    }
    auto const first_copy = first;
    auto const second_copy = second;
    send_object_event(this, static_cast<std::int32_t>(type), argument, first_copy, second_copy);
}

bool View::fire_checked_event(ViewEvent type, std::int32_t argument, Variant const* first, Variant const* second) {
    if (window == nullptr) {
        return false;
    }
    ObjectEventData data;
    data.first = *first;
    data.second = *second;
    data.argument = argument;
    data.type = static_cast<std::uint8_t>(type);
    auto handled = false;
    if (event_callback != nullptr) {
        handled = static_cast<GUIObjectEventCallback*>(event_callback.get())->handle_object_event(this, &data);
    }
    if (!handled) {
        handled = handle_object_event(&data);
    }
    return handled;
}

void View::focus_lost(FocusReason) {
    fire_simple_event(ViewEvent::action, 0);
}

bool View::press_if_enabled() {
    auto const enabled = is_enabled();
    if (enabled && is_enabled()) {
        fire_simple_event(ViewEvent::pressed, 0);
    }
    return enabled;
}

bool View::press(bool explain_when_disabled) {
    if (is_enabled()) {
        fire_simple_event(ViewEvent::pressed, 0);
        return true;
    }
    if (!explain_when_disabled) {
        return false;
    }
    explain_disabled();
    return true;
}

void View::set_foreground_color(std::uint32_t color) {
    if (foreground_color == color) {
        return;
    }
    foreground_color = color;
    fire_simple_event(ViewEvent::foreground_color_changed, static_cast<std::int32_t>(color));
    invalidate_on_change();
}

void View::set_window(Window* new_window) {
    auto* current = window;
    if (current != new_window) {
        if (!has_flag(flags, ViewFlag::animated)) {
            window = new_window;
        } else {
            if (current != nullptr) {
                current->remove_animated_view(this);
            }
            window = new_window;
            if (new_window != nullptr) {
                new_window->add_animated_view(this);
            }
        }
    }
    for (auto const& child : std::views::reverse(child_views)) {
        child->set_window(new_window);
    }
}

void View::set_visible(bool visible) {
    auto const current = flags;
    if (has_flag(current, ViewFlag::visible) == visible) {
        return;
    }
    flags = (current & ~flag_bit(ViewFlag::visible)) | (visible ? flag_bit(ViewFlag::visible) : 0u);
    if (!visible && has_focus() && has_focus() && window != nullptr) {
        set_focus_view(nullptr, FocusReason::pointer);
        View::invalidate(nullptr, nullptr);
    }
    View::invalidate(nullptr, nullptr);
}

void View::set_focuses_on_click(bool focuses) {
    flags = (flags & ~flag_bit(ViewFlag::no_focus_on_click)) | (focuses ? 0u : flag_bit(ViewFlag::no_focus_on_click));
}

void View::focus_on_click() {
    if (!has_flag(flags, ViewFlag::no_focus_on_click)) {
        set_focused(true);
    }
}

void View::set_default_button(bool default_button) {
    auto const current = flags;
    if (default_button == has_flag(current, ViewFlag::default_button)) {
        return;
    }
    flags = (current & ~flag_bit(ViewFlag::default_button)) | (default_button ? flag_bit(ViewFlag::default_button) : 0u);
    View::invalidate(nullptr, nullptr);
}

void View::set_localized(bool localized) {
    auto const current = flags;
    if (localized == has_flag(current, ViewFlag::localized)) {
        return;
    }
    flags = (current & ~flag_bit(ViewFlag::localized)) | (localized ? flag_bit(ViewFlag::localized) : 0u);
    invalidate_on_change();
}

void View::set_enabled_when_active(bool enabled_when_active) {
    auto const current = flags;
    if (enabled_when_active == has_flag(current, ViewFlag::enabled_when_active)) {
        return;
    }
    flags = (current & ~flag_bit(ViewFlag::enabled_when_active)) | (enabled_when_active ? flag_bit(ViewFlag::enabled_when_active) : 0u);
    invalidate_on_change();
}

void View::set_boolean_value(bool new_value) {
    if ((value == 0.0) != new_value) {
        return;
    }
    value = static_cast<double>(new_value);
    invalidate_on_change();
    fire_simple_event(ViewEvent::boolean_value_changed, static_cast<std::int32_t>(new_value));
}

void View::set_integer_value(std::int32_t new_value) {
    if (static_cast<std::int32_t>(value) == new_value) {
        return;
    }
    value = static_cast<double>(new_value);
    invalidate_on_change();
    fire_simple_event(ViewEvent::integer_value_changed, new_value);
}

void View::set_numeric_value(double new_value) {
    if (value == new_value) {
        return;
    }
    value = new_value;
    if (new_value == 0.0 && std::signbit(new_value)) {
        value = 0.0;
    }
    invalidate_on_change();
    Variant const number = new_value;
    Variant const second;
    fire_event(ViewEvent::numeric_value_changed, 0, number, second);
}

void View::set_rect(Rect const* requested) {
    auto const requested_rect = *requested;
    auto x = requested_rect.x;
    auto y = requested_rect.y;
    auto width = requested_rect.width == -1 ? default_size.width : requested_rect.width;
    auto height = requested_rect.height == -1 ? default_size.height : requested_rect.height;
    if (parent_view != nullptr && parent_view->as_scroll_view() == nullptr) {
        auto const client = parent_view->clamped_client_size();
        if (attachment.left) {
            x = attachment.left_margin;
            if (attachment.right) {
                width = client.width - (x + attachment.right_margin);
            }
            horizontal_layout_pending = false;
        } else if (attachment.right) {
            x = client.width - (width + attachment.right_margin);
            horizontal_layout_pending = false;
        }
        if (attachment.top) {
            y = attachment.top_margin;
            if (attachment.bottom) {
                height = client.height - (y + attachment.bottom_margin);
            }
            vertical_layout_pending = false;
        } else if (attachment.bottom) {
            y = client.height - (height + attachment.bottom_margin);
            vertical_layout_pending = false;
        }
    }
    auto const new_width = width > minimum_size.width ? width : minimum_size.width;
    auto const new_height = height > minimum_size.height ? height : minimum_size.height;
    if (x == rect.x && y == rect.y && new_width == rect.width && new_height == rect.height) {
        return;
    }
    View::invalidate(nullptr, nullptr);
    auto const old_width = rect.width;
    auto const old_height = rect.height;
    rect = {.x = x, .y = y, .width = new_width, .height = new_height};
    if (laying_out) {
        View::invalidate(nullptr, nullptr);
        return;
    }
    laying_out = true;
    if ((new_width != old_width || new_height != old_height) && !child_views.empty()) {
        auto const client_width = new_width - (insets.left + insets.right);
        auto const client_height = new_height - (insets.top + insets.bottom);
        for (auto const& child : child_views) {
            auto area = child->rect;
            if (child->attach(area, client_width, client_height)) {
                child->set_rect(&area);
            }
        }
    }
    if (rect.width != old_width || rect.height != old_height) {
        Size const size{.width = rect.width, .height = rect.height};
        size_changed(&size);
    }
    if (parent_view != nullptr) {
        parent_view->child_rect_changed(this);
        if (preferred_size.width == -1 || preferred_size.height == -1) {
            parent_view->child_preferred_size_changed(this);
        }
    }
    laying_out = false;
    View::invalidate(nullptr, nullptr);
}

IntrusivePointer<View> View::clone() {
    IntrusivePointer<View> result{new View()};
    copy_properties(result.get());
    return result;
}

void View::copy_properties(View* target) {
    target->set_identifier_string(identifier);
    target->set_background_color(background_color);
    target->set_foreground_color(foreground_color);
    target->set_numeric_value(this->numeric_value());
    target->set_string_value_checked(string_value().c_str());
    target->set_text_string(text);
    target->set_rect(&rect);
    target->set_preferred_size(preferred_size.width, preferred_size.height);
    target->tooltip = tooltip;
    target->set_visible((flags & flag_bit(ViewFlag::visible)) != 0);
    target->set_enabled(is_enabled());
    target->set_default_button((flags & flag_bit(ViewFlag::default_button)) != 0);
    if (target->appearance_option != appearance_option) {
        target->appearance_option = appearance_option;
        target->View::invalidate(nullptr, nullptr);
    }
    target->set_attachment(attachment);
    target->flags = (target->flags & ~flag_bit(ViewFlag::focusable)) | (flags & flag_bit(ViewFlag::focusable));
}

void View::set_attachment(Attachment const& new_attachment) {
    attachment = new_attachment;
    if (!attachment.left && !attachment.right && !attachment.top && !attachment.bottom) {
        return;
    }
    if (parent_view == nullptr) {
        return;
    }
    auto area = rect;
    auto const client = parent_view->clamped_client_size();
    if (attach(area, client.width, client.height)) {
        this->set_rect(&area);
    }
}

void View::update_preferred_size() {
    if (!has_flag(flags, ViewFlag::sized_by_children)) {
        return;
    }
    auto const count = static_cast<std::int32_t>(child_views.size());
    Point extent;
    if (count >= 1) {
        extent = {.x = -0x7fffffff - 1, .y = -0x7fffffff - 1};
        for (std::uint32_t index = 0; index < static_cast<std::uint32_t>(count); ++index) {
            auto const child = child_views[index];
            auto const child_rect = child->rect;
            auto const right = child_rect.width + child_rect.x;
            auto const bottom = child_rect.height + child_rect.y;
            extent.x = right > extent.x ? right : extent.x;
            extent.y = bottom > extent.y ? bottom : extent.y;
        }
    }
    auto const padded_width = padding.width + extent.x;
    auto const padded_height = padding.height + extent.y;
    Size const size{
        .width = minimum_size.width > padded_width ? minimum_size.width : padded_width,
        .height = minimum_size.height > padded_height ? minimum_size.height : padded_height,
    };
    if (preferred_size.width == size.width && preferred_size.height == size.height) {
        return;
    }
    preferred_size = size;
    notify_preferred_size_changed();
}

void View::set_preferred_size(std::int32_t width, std::int32_t height) {
    auto const new_width = minimum_size.width > width ? minimum_size.width : width;
    auto const new_height = minimum_size.height > height ? minimum_size.height : height;
    if (preferred_size.width == new_width && preferred_size.height == new_height) {
        return;
    }
    preferred_size = {.width = new_width, .height = new_height};
    notify_preferred_size_changed();
}

void View::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    GUIObject::apply_skin_style(skin, skin_class, style);
    Insets child_insets;
    style->find_insets("childInsets", &child_insets, true);
    style->find_size("minSize", &minimum_size, true);
    style->find_size("defaultSize", &default_size, true);
    if (style->repaints_on_hover) {
        flags = flags | flag_bit(ViewFlag::refreshes_on_hover);
    }
    style->find_color("defaultBackgroundColor", &background_color);
    style->find_color("defaultForegroundColor", &foreground_color);
    insets = child_insets;
    View::invalidate(nullptr, nullptr);
    if (preferred_size.width < minimum_size.width || preferred_size.height < minimum_size.height) {
        preferred_size = {
            .width = minimum_size.width > preferred_size.width ? minimum_size.width : preferred_size.width,
            .height = minimum_size.height > preferred_size.height ? minimum_size.height : preferred_size.height,
        };
        notify_preferred_size_changed();
    }
    this->set_rect(&rect);
    View::invalidate(nullptr, nullptr);
}

bool View::handle_object_event(ObjectEventData const* data) {
    if (data->type != static_cast<std::uint8_t>(ViewEvent::pressed) || window == nullptr) {
        return false;
    }
    if (!has_identifier("gui.ok") && !has_identifier("gui.cancel")) {
        return false;
    }
    window->fire_activated_event(0);
    return true;
}

bool View::is_default_button_candidate() const {
    if (!is_enabled()) {
        return false;
    }
    auto const* owner = window;
    if (owner == nullptr || !owner->shown || !::has_flag(owner->style, WindowStyle::modal)) {
        return false;
    }
    if (!has_flag(flags, ViewFlag::default_button) && identifier != "gui.ok") {
        return false;
    }
    return is_application_active();
}

Size View::client_size() const {
    auto width = rect.width - (insets.left + insets.right);
    auto height = rect.height - (insets.top + insets.bottom);
    return {
        .width = width > 0 ? width : 0,
        .height = height > 0 ? height : 0,
    };
}

bool View::is_enabled() const {
    return (flags & static_cast<std::uint32_t>(ViewFlag::enabled)) != 0;
}

bool View::boolean_value() const {
    return value != 0.0;
}

std::int32_t View::integer_value() const {
    return static_cast<std::int32_t>(value);
}

double View::numeric_value() const {
    return value;
}

Window* View::containing_window() const {
    return window;
}

bool View::has_focus() const {
    return focus_view() == this;
}

std::int32_t View::index_of_child_view(View const* child) const {
    auto const count = child_views.size();
    for (std::size_t index = 0; index < count; ++index) {
        if (child_views[index].get() == child) {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}

IntrusivePointer<View> View::child_view_at(std::int32_t index) const {
    return child_views[static_cast<std::size_t>(index)];
}

bool View::is_shown() const {
    auto const* view = this;
    while ((view->flags & flag_bit(ViewFlag::visible)) != 0) {
        if (view->parent_view == nullptr) {
            return view->window != nullptr;
        }
        view = view->parent_view;
    }
    return false;
}

bool View::contains_view(View const* view) const {
    for (auto const& child : child_views) {
        if (child.get() == view || child->contains_view(view)) {
            return true;
        }
    }
    return false;
}

Rect View::children_bounds() const {
    auto const count = static_cast<std::int32_t>(child_views.size());
    if (count < 1) {
        return {};
    }
    std::int32_t minimum_x = 0x7fffffff;
    std::int32_t minimum_y = 0x7fffffff;
    std::int32_t maximum_x = -0x7fffffff - 1;
    std::int32_t maximum_y = -0x7fffffff - 1;
    for (std::int32_t index = 0; index < count; ++index) {
        auto const child = child_views[static_cast<std::size_t>(index)];
        auto const child_rect = child->rect;
        auto const bottom = child_rect.height + child_rect.y;
        maximum_y = bottom > maximum_y ? bottom : maximum_y;
        auto const right = child_rect.width + child_rect.x;
        maximum_x = right > maximum_x ? right : maximum_x;
        minimum_y = child_rect.y < minimum_y ? child_rect.y : minimum_y;
        minimum_x = child_rect.x < minimum_x ? child_rect.x : minimum_x;
    }
    return {
        .x = minimum_x,
        .y = minimum_y,
        .width = maximum_x - minimum_x,
        .height = maximum_y - minimum_y,
    };
}

bool View::visible_rect(Rect* result) const {
    Point const origin;
    Point const size{.x = rect.width, .y = rect.height};
    auto top_left = origin;
    auto bottom_right = size;
    if (window != nullptr) {
        window->view_to_screen(this, &origin, &top_left);
        window->view_to_screen(this, &size, &bottom_right);
    }
    for (auto const* parent = parent_view; parent != nullptr; parent = parent->parent_view) {
        auto local_top_left = top_left;
        auto local_bottom_right = bottom_right;
        if (parent->window != nullptr) {
            parent->window->screen_to_view(parent, &top_left, &local_top_left);
            parent->window->screen_to_view(parent, &bottom_right, &local_bottom_right);
        }
        if (parent->insets.left > local_top_left.x) {
            local_top_left.x = parent->insets.left;
        }
        auto const right_edge = parent->rect.width - parent->insets.right;
        if (local_bottom_right.x > right_edge) {
            local_bottom_right.x = right_edge;
        }
        if (local_top_left.y < 0) {
            local_top_left.y = 0;
        }
        if (parent->insets.top > local_top_left.y) {
            local_top_left.y = parent->insets.top;
        }
        auto const bottom_edge = parent->rect.height - parent->insets.bottom;
        if (local_bottom_right.y > bottom_edge) {
            local_bottom_right.y = bottom_edge;
        }
        top_left = local_top_left;
        bottom_right = local_bottom_right;
        if (parent->window != nullptr) {
            parent->window->view_to_screen(parent, &local_top_left, &top_left);
            parent->window->view_to_screen(parent, &local_bottom_right, &bottom_right);
        }
    }
    auto local_top_left = top_left;
    auto local_bottom_right = bottom_right;
    if (window != nullptr) {
        window->screen_to_view(this, &top_left, &local_top_left);
        window->screen_to_view(this, &bottom_right, &local_bottom_right);
    }
    result->x = local_top_left.x;
    result->y = local_top_left.y;
    if (local_bottom_right.x > local_top_left.x && local_bottom_right.y > local_top_left.y) {
        result->width = local_bottom_right.x - local_top_left.x;
        result->height = local_bottom_right.y - local_top_left.y;
        return true;
    }
    result->width = 0;
    result->height = 0;
    return false;
}

Rect View::visible_screen_rect() const {
    Rect area;
    if (!visible_rect(&area)) {
        area = rect;
    }
    Point const corner{.x = area.x, .y = area.y};
    auto screen_corner = corner;
    if (window != nullptr) {
        window->view_to_screen(this, &corner, &screen_corner);
    }
    area.x = screen_corner.x;
    area.y = screen_corner.y;
    return area;
}

Point View::visible_screen_end() const {
    auto const area = visible_screen_rect();
    return {.x = area.x + area.width, .y = area.y + area.height};
}

void View::view_to_screen(Point const* point, Point* result) const {
    if (window == nullptr) {
        *result = *point;
        return;
    }
    window->view_to_screen(this, point, result);
}

void View::screen_to_view(Point const* point, Point* result) const {
    if (window == nullptr) {
        *result = *point;
        return;
    }
    window->screen_to_view(this, point, result);
}

void View::invalidate(Point const*, Size const*) {
    if (window == nullptr) {
        return;
    }
    Rect area;
    window->view_rect_in_window(this, &area);
    window->invalidate(true, &area);
}

void View::invalidate_area(Rect const* area) {
    if (window == nullptr) {
        return;
    }
    Rect invalid_area;
    window->view_rect_in_window(this, &invalid_area);
    if (area != nullptr) {
        invalid_area = {
            .x = invalid_area.x + area->x,
            .y = invalid_area.y + area->y,
            .width = area->width,
            .height = area->height,
        };
    }
    window->invalidate(true, &invalid_area);
}

void View::set_background_color(std::uint32_t color) {
    if (background_color == color) {
        return;
    }
    background_color = color;
    View::invalidate(nullptr, nullptr);
}

void View::set_enabled(bool enabled) {
    if (is_enabled() == enabled) {
        return;
    }
    auto const enabled_flag = static_cast<std::uint32_t>(ViewFlag::enabled);
    flags = (flags & ~enabled_flag) | (enabled ? enabled_flag : 0x0u);
    if (has_focus() && has_focus() && window != nullptr) {
        set_focus_view(nullptr, FocusReason::pointer);
        View::invalidate(nullptr, nullptr);
    }
    for (auto const& element : elements) {
        element->enabled = enabled;
    }
    if (repaints_on_change) {
        View::invalidate(nullptr, nullptr);
    }
}

void View::set_insets(Insets new_insets) {
    insets = new_insets;
    View::invalidate(nullptr, nullptr);
}

void View::set_child_origin(Point const& origin, bool repaint) {
    child_origin = origin;
    if (repaint) {
        View::invalidate(nullptr, nullptr);
    }
}

void View::swap_child_views(std::int32_t first, std::int32_t second) {
    if (first == second || first < 0) {
        return;
    }
    auto const count = static_cast<std::int32_t>(child_views.size());
    if (count <= second || second < 0 || count <= first) {
        return;
    }
    std::swap(child_views[static_cast<std::uint32_t>(first)], child_views[static_cast<std::uint32_t>(second)]);
    View::invalidate(nullptr, nullptr);
}

void View::mouse_entered() {
    auto const previous = flags;
    flags = previous | flag_bit(ViewFlag::mouse_over);
    if (refreshes_on_hover(previous)) {
        View::invalidate(nullptr, nullptr);
    }
}

void View::mouse_exited() {
    auto const previous = flags;
    flags = previous & ~0x2u;
    if (refreshes_on_hover(previous)) {
        View::invalidate(nullptr, nullptr);
    }
    for (auto const& element : elements) {
        if (!element->hovered) {
            continue;
        }
        element->hovered = false;
        if (!element->repaints_on_hover || window == nullptr) {
            continue;
        }
        Rect view_area;
        window->view_rect_in_window(this, &view_area);
        auto area = element_area(view_area, *element);
        window->invalidate(true, &area);
    }
}

bool View::mouse_moved(Point const* point) {
    auto changed = false;
    for (auto const& element : elements) {
        if (!element->visible) {
            continue;
        }
        auto const repaints = element->repaints_on_hover;
        auto const& area = element->rect;
        auto const inside = area.x <= point->x && area.y <= point->y && area.width + area.x > point->x && area.height + area.y > point->y;
        if (element->hovered == inside) {
            changed = changed || repaints;
            continue;
        }
        element->hovered = inside;
        if (!repaints) {
            continue;
        }
        changed = true;
        if (window == nullptr) {
            continue;
        }
        Rect view_area;
        window->view_rect_in_window(this, &view_area);
        auto invalid_area = element_area(view_area, *element);
        window->invalidate(true, &invalid_area);
    }
    if (refreshes_on_hover(flags)) {
        return true;
    }
    return highlights_on_hover() || changed;
}

void View::page_size_changed(Size const*) {}

View::~View() {
    elements.clear();
    for (auto const& child : std::views::reverse(child_views)) {
        child->parent_view = nullptr;
        child->set_window(nullptr);
    }
    child_views.clear();
}

bool View::iterate_while(std::function<bool(View* const&)> const& visitor) {
    auto* const self = this;
    if (!visitor(self)) {
        return false;
    }
    for (auto const& child : child_views) {
        if (!child->iterate_while(visitor)) {
            return false;
        }
    }
    return true;
}

void View::iterate(ViewIteratorCallback* callback) {
    callback->begin();
    iterate_recursively(callback);
    callback->end();
}

void View::iterate_recursively(ViewIteratorCallback* callback) {
    if (!callback->continues) {
        return;
    }
    callback->visit(this);
    if (!callback->descends_into(this)) {
        return;
    }
    auto const count = child_views.size();
    for (std::size_t index = 0; index < count && callback->continues; ++index) {
        child_views[index]->iterate_recursively(callback);
    }
}

View* View::as_view() {
    return this;
}

bool View::can_cut() const {
    return false;
}

void View::cut() {}

bool View::can_copy() const {
    return false;
}

void View::copy() {}

bool View::can_paste() const {
    return false;
}

void View::paste() {}

bool View::can_select_all() const {
    return false;
}

void View::select_all() {}

bool View::highlights_on_hover() const {
    return true;
}

bool View::mouse_double_click(MouseButton, Point const*) {
    return false;
}

bool View::mouse_wheel(WheelMotion const*) {
    return false;
}

bool View::character_typed(std::uint32_t) {
    return false;
}

bool View::activate() {
    return false;
}

std::int32_t View::integer_property(char const* name) const {
    if (std::strcmp(name, "width") == 0) {
        return rect.width;
    }
    if (std::strcmp(name, "height") == 0) {
        return rect.height;
    }
    if (std::strcmp(name, "foregroundColor") == 0) {
        return static_cast<std::int32_t>(foreground_color);
    }
    if (std::strcmp(name, "backgroundColor") == 0) {
        return static_cast<std::int32_t>(background_color);
    }
    return 0;
}

std::string View::title_text() const {
    if (has_flag(flags, ViewFlag::localized) && !identifier.empty()) {
        if (auto const* localized = localized_text(identifier); localized != nullptr) {
            return *localized;
        }
    }
    return text;
}

bool View::string_property(char const* name, std::string* result) {
    if (std::strcmp(name, "stringvalue") == 0) {
        *result = string_value();
        return true;
    }
    if (std::strcmp(name, "title") != 0) {
        return GUIObject::string_property(name, result);
    }
    std::string const* title = nullptr;
    if (has_flag(flags, ViewFlag::localized) && !identifier.empty()) {
        title = localized_text(identifier);
    }
    if (title == nullptr) {
        title = &text;
    }
    *result = std::string(*title);
    return true;
}

void View::apply_skin_recursively(Skin* applied) {
    apply_skin(applied);
    for (auto const& element : elements) {
        element->apply_skin(applied);
    }
    for (auto const& child : child_views) {
        child->apply_skin_recursively(applied);
    }
    View::invalidate(nullptr, nullptr);
}

char const* View::skin_class_name() const {
    return "view";
}

bool View::accepts_focus() {
    return false;
}

void View::focus_gained(FocusReason) {}

void View::size_changed(Size const*) {}

void View::update(std::int32_t, float) {}

bool View::mouse_button(MouseButton, bool, Point const*, KeyModifier const*) {
    return false;
}

bool View::key_down(KeyCode, std::int32_t, KeyAction) {
    return false;
}

bool View::mouse_cursor(Point const*, IntrusivePointer<SystemCursor>* cursor) {
    cursor->reset();
    return true;
}

bool View::navigate(NavigationEvent const*) {
    return false;
}

bool View::gesture(std::uint32_t, Point const*, float) {
    return false;
}

void View::child_rect_changed(View*) {
    if (!has_flag(flags, ViewFlag::sized_by_children)) {
        return;
    }
    update_preferred_size();
}

void View::child_preferred_size_changed(View*) {}

bool View::fire_mouse_down(MouseButton button, Point const* point) {
    auto const enabled = is_enabled();
    if (enabled) {
        fire_mouse_event(ViewEvent::mouse_down, button, *point);
    }
    return enabled;
}

bool View::fire_mouse_up(MouseButton button, Point const* point) {
    auto const enabled = is_enabled();
    if (enabled) {
        fire_mouse_event(ViewEvent::mouse_up, button, *point);
    }
    return enabled;
}

bool View::fire_mouse_moved(Point const* point) {
    auto const enabled = is_enabled();
    if (enabled) {
        Variant const first = point->y;
        Variant const second;
        fire_event(ViewEvent::mouse_moved, point->x, first, second);
    }
    return enabled;
}

bool View::fire_double_click(MouseButton button, Point const* point) {
    auto const enabled = is_enabled();
    if (enabled) {
        fire_mouse_event(ViewEvent::double_click, button, *point);
    }
    return enabled;
}

void View::explain_disabled() {
    if (disabled_message.empty()) {
        return;
    }
    std::string title;
    if (!text.empty()) {
        title = text;
    } else {
        title.assign(EngineInitParameters::instance().application_name.c_str());
    }
    auto const buttons = MessageDialogFlag::ok | MessageDialogFlag::info_icon;
    MessageDialog::show_modal(title.c_str(), disabled_message.c_str(), &buttons);
}

void View::set_focused(bool focused) {
    if ((focus_view() == this) == focused) {
        return;
    }
    if (window == nullptr) {
        return;
    }
    if (focused) {
        if (!accepts_focus()) {
            return;
        }
        auto const* root = this;
        while (true) {
            if (!has_flag(root->flags, ViewFlag::visible)) {
                return;
            }
            if (root->parent_view == nullptr) {
                break;
            }
            root = root->parent_view;
        }
        if (root->window == nullptr) {
            return;
        }
        set_focus_view(this, FocusReason::pointer);
    } else {
        set_focus_view(nullptr, FocusReason::pointer);
    }
    if (window == nullptr) {
        return;
    }
    Rect area;
    window->view_rect_in_window(this, &area);
    window->invalidate(true, &area);
}

ButtonView* View::as_button_view() {
    return nullptr;
}

CanvasView* View::as_canvas_view() {
    return nullptr;
}

ImageView* View::as_image_view() {
    return nullptr;
}

LabelView* View::as_label_view() {
    return nullptr;
}

ScrollView* View::as_scroll_view() {
    return nullptr;
}

CheckBoxView* View::as_check_box_view() {
    return nullptr;
}

TextFieldView* View::as_text_field_view() {
    return nullptr;
}

ListView* View::as_list_view() {
    return nullptr;
}

ColorFieldView* View::as_color_field_view() {
    return nullptr;
}

BorderView* View::as_border_view() {
    return nullptr;
}

ComboBoxView* View::as_combo_box_view() {
    return nullptr;
}

SpinButtonView* View::as_spin_button_view() {
    return nullptr;
}

ImageMapView* View::as_image_map_view() {
    return nullptr;
}

ToolButtonView* View::as_tool_button_view() {
    return nullptr;
}

TreeView* View::as_tree_view() {
    return nullptr;
}

TableView* View::as_table_view() {
    return nullptr;
}

SliderView* View::as_slider_view() {
    return nullptr;
}

ProgressView* View::as_progress_view() {
    return nullptr;
}

RadioButtonGroupView* View::as_radio_button_group_view() {
    return nullptr;
}

RadioButtonView* View::as_radio_button_view() {
    return nullptr;
}

HTMLView* View::as_html_view() {
    return nullptr;
}

TabView* View::as_tab_view() {
    return nullptr;
}

MenuBarView* View::as_menu_bar_view() {
    return nullptr;
}

GridView* View::as_grid_view() {
    return nullptr;
}

HorizontalLineView* View::as_horizontal_line_view() {
    return nullptr;
}

SplitterView* View::as_splitter_view() {
    return nullptr;
}

void View::add_element(GUIRectElementObject* element) {
    if (element == nullptr) {
        return;
    }
    elements.push_back(IntrusivePointer<GUIRectElementObject>::retained(element));
}

void View::set_sized_by_children(bool enabled, std::int32_t width, std::int32_t height) {
    padding.width = width;
    padding.height = height;
    if (static_cast<std::uint32_t>(enabled) == (flags & static_cast<std::uint32_t>(ViewFlag::sized_by_children)) >> 7) {
        return;
    }
    flags = (flags & ~static_cast<std::uint32_t>(ViewFlag::sized_by_children)) | (enabled ? static_cast<std::uint32_t>(ViewFlag::sized_by_children) : 0);
    if (enabled) {
        update_preferred_size();
    }
}

void View::set_animated(bool animated) {
    if (static_cast<std::uint32_t>(animated) == (flags & static_cast<std::uint32_t>(ViewFlag::animated)) >> 5) {
        return;
    }
    if ((flags & static_cast<std::uint32_t>(ViewFlag::animated)) != 0 && window != nullptr) {
        window->remove_animated_view(this);
    }
    flags = (flags & ~static_cast<std::uint32_t>(ViewFlag::animated)) | (animated ? static_cast<std::uint32_t>(ViewFlag::animated) : 0);
    if (animated && window != nullptr) {
        window->add_animated_view(this);
    }
}

View::View() {
    apply_current_skin();
}

bool View::add_child_view(IntrusivePointer<View> const* child) {
    ASSERT(child_views.size() < static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()));
    auto* added = child->get();
    auto* previous_parent = added->parent_view;
    if (previous_parent != this) {
        auto const held_child = IntrusivePointer<View>::retained(added);
        if (previous_parent != nullptr) {
            previous_parent->remove_child_view(child->get());
        }
        child_views.push_back(*child);
        auto* view = child->get();
        view->parent_view = this;
        view->set_window(window);
        view = child->get();
        auto const client_width = std::max(rect.width - (insets.left + insets.right), 0);
        auto const client_height = std::max(rect.height - (insets.top + insets.bottom), 0);
        auto area = view->rect;
        auto const& placement = view->attachment;
        auto const horizontal = placement.left || placement.right;
        if (placement.left) {
            area.x = placement.left_margin;
            if (placement.right) {
                area.width = client_width - (placement.left_margin + placement.right_margin);
            }
        } else if (placement.right) {
            area.x = client_width - (area.width + placement.right_margin);
        }
        if (horizontal) {
            view->horizontal_layout_pending = false;
        }
        if (placement.top) {
            area.y = placement.top_margin;
            if (placement.bottom) {
                area.height = client_height - (placement.top_margin + placement.bottom_margin);
            }
        } else if (placement.bottom) {
            area.y = client_height - (area.height + placement.bottom_margin);
        }
        if (placement.top || placement.bottom) {
            view->vertical_layout_pending = false;
        }
        if (horizontal || placement.top || placement.bottom) {
            view->set_rect(&area);
        }
    }
    if ((flags & static_cast<std::uint32_t>(ViewFlag::sized_by_children)) != 0) {
        update_preferred_size();
    }
    if (previous_parent != this && window != nullptr) {
        Rect area;
        window->view_rect_in_window(this, &area);
        window->invalidate(true, &area);
    }
    return previous_parent != this;
}

bool View::remove_child_view(View* child) {
    if (window != nullptr && contains_view(child)) {
        if (focus_view() == child) {
            set_focus_view(nullptr, FocusReason::pointer);
        }
        if (window->default_button_view.get() == child) {
            window->set_default_button_view(nullptr);
        }
    }
    auto const found = std::ranges::find(child_views, child, &IntrusivePointer<View>::get);
    auto removed = false;
    if (found != child_views.end()) {
        child->parent_view = nullptr;
        child->set_window(nullptr);
        child_views.erase(found);
        removed = true;
    }
    if ((flags & static_cast<std::uint32_t>(ViewFlag::sized_by_children)) != 0) {
        update_preferred_size();
    }
    if (removed && window != nullptr) {
        Rect area;
        window->view_rect_in_window(this, &area);
        window->invalidate(true, &area);
    }
    return removed;
}

void View::set_content_flag(bool content) {
    flags = (flags & ~static_cast<std::uint32_t>(ViewFlag::content_view)) | (content ? static_cast<std::uint32_t>(ViewFlag::content_view) : 0);
}

void View::paint(Graphics* graphics) {
    draw_skin(graphics, nullptr);
    for (auto const& element : elements) {
        element->paint(graphics);
    }
}

void View::prepaint() {
}

void View::render(GuiRenderer*) {
}

void View::render_recursively(GuiRenderer* gui_renderer) {
    render(gui_renderer);
    for (auto const& child : child_views) {
        child->render_recursively(gui_renderer);
    }
}

void View::validate_rect(Rect const* area) {
    if (window == nullptr) {
        return;
    }
    Rect rect;
    window->view_rect_in_window(this, &rect);
    if (area != nullptr) {
        rect = {.x = rect.x + area->x, .y = rect.y + area->y, .width = area->width, .height = area->height};
    }
    window->add_validated_rect(&rect);
}

void View::broadcast(GUIObjectIteratorCallback* callback) {
    callback->begin();
    broadcast_recursively(callback);
    callback->end();
}

void View::broadcast_recursively(GUIObjectIteratorCallback* callback) {
    if (!callback->continues) {
        return;
    }
    callback->visit(this);
    if (!callback->continues) {
        return;
    }
    broadcast_extra_views(callback);
    auto const descends = callback->descends_into(this);
    if (!descends || !callback->continues) {
        return;
    }
    for (auto const& child : child_views) {
        child->broadcast_recursively(callback);
        if (!callback->continues) {
            return;
        }
    }
}

std::string const* View::tooltip_text() {
    if ((flags & static_cast<std::uint32_t>(ViewFlag::localized)) != 0) {
        if (!identifier.empty()) {
            std::string key = identifier;
            key.append(".tooltip");
            if (auto const* localized = localized_text(key); localized != nullptr) {
                return localized;
            }
        }
    }
    return &tooltip;
}

void View::broadcast_extra_views(GUIObjectIteratorCallback*) {}

void View::text_changed() {}
}
