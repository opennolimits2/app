#include "engine/gui/combo_box_view.hpp"

#include "engine/allege.hpp"
#include "engine/gui/combo_box_border_view.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_combo_box_view.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_event_callback.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_rect_element_object.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/image_proxy.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>

namespace engine::gui {
char const* ComboBoxView::Knob::skin_class_name() const {
    return "comboboxKnob";
}

void ComboBoxView::insert_item(std::unique_ptr<ListItem> item, bool refresh) {
    list->add_item(std::move(item), false);
    if (selected_index == -1) {
        selected_index = 0;
    }
    auto const enabled = is_enabled();
    knob->enabled = enabled && list->items.size() != 0;
    if (!refresh) {
        return;
    }
    list->mark_selected_items(selected_index);
    list->layout();
    invalidate_area(nullptr);
}

void ComboBoxView::add_item(char const* text, bool refresh) {
    insert_item(create_list_item(text), refresh);
}

void ComboBoxView::clear_items(bool refresh) {
    auto* const target = list.get();
    for (auto const& item : target->items) {
        if (item->selected) {
            item->selected = false;
            target->selection_changed = true;
        }
    }
    target->items.clear();
    target->anchor_index = -1;
    selected_index = -1;
    auto const enabled = is_enabled();
    knob->enabled = enabled && target->items.size() != 0;
    if (!refresh) {
        return;
    }
    target->mark_selected_items(selected_index);
    target->layout();
    invalidate_area(nullptr);
}

void ComboBoxView::select_item(std::int32_t index, bool refresh) {
    auto* const target = list.get();
    auto const count = static_cast<std::int32_t>(target->items.size());
    auto const valid = count > index && index > -2 ? index : -1;
    auto const chosen = count > 0 && valid == -1 ? 0 : valid;
    selected_index = chosen;
    if (refresh) {
        target->mark_selected_items(chosen);
        target->layout();
        invalidate_area(nullptr);
    }
    if (chosen != integer_value()) {
        View::set_integer_value(chosen);
    }
    Variant first;
    Variant second;
    fire_event(ViewEvent::combo_selection_changed, selected_index, first, second);
}

void ComboBoxView::refresh_items() {
    list->mark_selected_items(selected_index);
    list->layout();
    invalidate_area(nullptr);
}

namespace {
constexpr auto popup_style = WindowStyle::translucent | WindowStyle::input_filter | WindowStyle::skinless | WindowStyle::topmost;

constexpr std::int32_t MINIMUM_POPUP_SPACE = 0x1e;

bool popup_is_open(Window const* popup) {
    return popup->shown && !popup->fading_out;
}
}

ComboBoxView::ComboBoxView() {
    auto* const created_knob = new Knob();
    created_knob->apply_current_skin();
    knob.reset(created_knob);
    knob->enabled = false;
    add_element(knob.get());
    auto const style = popup_style;
    auto created_window = create_window(&style);
    popup = std::move(created_window);
    list.reset(new ListView(ListFlag::single_selection | ListFlag::wide_selection | ListFlag::remembers_anchor | ListFlag::confirms_on_focus_lost));
    Attachment const attachment = {
        .left = true,
        .right = true,
        .top = true,
        .bottom = true,
        .left_margin = 0,
        .right_margin = 0,
        .top_margin = 0,
        .bottom_margin = 0,
    };
    list->set_attachment(attachment);
    auto scroll = create_scroll_view();
    scroll->add_child(list.get());
    IntrusivePointer<BorderView> created_border{new ComboBoxBorderView()};
    created_border->apply_current_skin();
    border = std::move(created_border);
    border->set_attachment(attachment);
    border->add_child(scroll.get());
    popup->content_view_object()->add_child(border.get());
    IntrusivePointer<RefObject> list_callback_reference{new ObjectEventCallbackMemberImpl<ComboBoxView>(this, &ComboBoxView::list_event)};
    list->set_event_callback(list_callback_reference);
    IntrusivePointer<RefObject> popup_callback{new WindowEventCallbackImpl<ComboBoxView>(this, &ComboBoxView::popup_event)};
    auto* const popup_callback_object = popup_callback.get();
    popup->set_event_callback(&popup_callback_object);
    flags |= static_cast<std::uint32_t>(ViewFlag::focusable);
    apply_current_skin();
    popup_callback.reset();
    list_callback_reference.reset();
    scroll.reset();
}

ComboBoxView::~ComboBoxView() {
    if (popup != nullptr && popup_is_open(popup.get())) {
        popup->hide();
    }
}

IntrusivePointer<View> ComboBoxView::clone() {
    auto* const copy = new ComboBoxView();
    copy_properties(copy);
    return IntrusivePointer<View>{copy};
}

void ComboBoxView::set_enabled(bool enabled) {
    View::set_enabled(enabled);
    auto const is_enabled = this->is_enabled();
    knob->enabled = is_enabled && static_cast<std::int32_t>(list->items.size()) > 0;
}

void ComboBoxView::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    View::apply_skin_style(skin, skin_class, style);
    auto loaded_font = style->find_font("font");
    font = std::move(loaded_font);
    style->find_color("textColor", &text_color);
    style->find_color("disabledTextColor", &disabled_text_color);
    style->find_size("borderSize", &border_size, true);
    style->find_size("knobSize", &knob_size, true);
    style->find_integer("textOffsetX", &text_offset_x, true);
    style->find_integer("textOffsetY", &text_offset_y, true);
    set_preferred_size(default_size.width, default_size.height);
}

void ComboBoxView::set_integer_value(std::int32_t index) {
    select_item(index, true);
}

void ComboBoxView::paint(Graphics* graphics) {
    draw_skin(graphics, nullptr);
    if (font != nullptr && selected_index != -1) {
        auto const font_height = font->height();
        graphics->set_font(font.get());
        auto const* const item = list->items[static_cast<std::size_t>(selected_index)].get();
        auto element = IntrusivePointer<ImageProxy>::retained(static_cast<ImageProxy*>(item->selected_element.get()));
        std::int32_t text_x = 0;
        std::int32_t text_y = 0;
        if (element.get() != nullptr) {
            auto const size = element->image_size();
            auto const font_pixels = static_cast<std::int32_t>(font_height);
            auto element_y = text_offset_y + border_size.height;
            auto const difference = size.height - font_pixels;
            if (difference > 0) {
                text_y = difference >> 1;
            } else if (difference < 0) {
                element_y += (font_pixels - size.height) >> 1;
            }
            text_x = size.width;
            auto const previous_mode = graphics->set_blend_mode(BlendMode::alpha_blend);
            Rect const bitmap_area = {
                .x = border_size.width + text_offset_x,
                .y = element_y,
                .width = size.width,
                .height = size.height,
            };
            if (graphics->visible_part(&bitmap_area, nullptr)) {
                if (!element->resolved) {
                    element->update();
                }
                auto const bitmap = element->bitmap();
                if (bitmap.get() != nullptr) {
                    graphics->draw_bitmap_region(bitmap_area.x, bitmap_area.y, bitmap.get(), 0, 0, size.width,
                                                 size.height);
                }
            }
            graphics->set_blend_mode(previous_mode);
            element.reset();
        } else {
            text_x = text_offset_x + border_size.width;
            text_y = text_offset_y + border_size.height;
        }
        Rect const clip = {
            .x = border_size.width,
            .y = border_size.height,
            .width = rect.width - border_size.width * 2,
            .height = rect.height - border_size.height * 2,
        };
        if (clip.width >= 1 && clip.height >= 1) {
            graphics->set_color(is_enabled() ? text_color : disabled_text_color);
            graphics->push_clip(&clip, false);
            graphics->draw_wide_text(text_x, text_y, LabelAlignment::start, LabelAlignment::start, item->wide_text.data(), item->wide_text.size());
            graphics->pop_clip();
        }
    }
    knob->rect.x = rect.width - knob_size.width;
    knob->rect.y = 0;
    knob->rect.width = knob_size.width;
    knob->rect.height = knob_size.height;
    auto* const painted_knob = knob.get();
    painted_knob->focused = has_focus();
    painted_knob->paint(graphics);
}

bool ComboBoxView::mouse_moved(Point const* point) {
    if (!popup->shown) {
        return true;
    }
    if (window == nullptr) {
        return true;
    }
    Point screen;
    view_to_screen(point, &screen);
    auto const& area = popup->rect;
    if (area.x > screen.x || area.y > screen.y || area.x + area.width <= screen.x || area.y + area.height <= screen.y) {
        return true;
    }
    send_release_mouse_capture_event();
    return true;
}

bool ComboBoxView::mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const*) {
    auto const enabled = knob->enabled;
    if (button != MouseButton::left || !enabled) {
        return enabled;
    }
    if (down) {
        if (!popup->shown) {
            open_list(true);
        }
    } else {
        auto const inside = point->x >= 0 && point->y >= 0 && rect.width > point->x && rect.height > point->y;
        if (!inside && popup_is_open(popup.get())) {
            popup->hide();
            opened_by_pointer = false;
        }
    }
    auto const pressed = popup_is_open(popup.get());
    if (knob->pressed != pressed) {
        knob->pressed = pressed;
        invalidate_area(nullptr);
    }
    return true;
}

void ComboBoxView::open_list(bool by_pointer) {
    opened_by_pointer = by_pointer;
    Point const origin;
    Point screen;
    view_to_screen(&origin, &screen);
    Point const position = {.x = screen.x, .y = screen.y + rect.height + 1};
    auto const available = screen_size()->height - position.y;
    auto const maximum_height = (available > MINIMUM_POPUP_SPACE ? available : MINIMUM_POPUP_SPACE) - 10;
    for (auto pass = 0; pass < 2; ++pass) {
        auto const& preferred = border->preferred_size;
        auto const width = rect.width > preferred.width ? rect.width : preferred.width;
        auto const height = maximum_height < preferred.height ? maximum_height : preferred.height;
        popup->set_content_rect(&position, width, height);
    }
    auto* const target = list.get();
    auto const count = static_cast<std::int32_t>(target->items.size());
    auto const selection = selected_index < count && selected_index > -2 ? selected_index : -1;
    auto changed = false;
    if (has_flag(target->flags, ListFlag::single_selection)) {
        changed = target->selected_index() != selection;
    }
    for (std::int32_t index = 0; index < count; ++index) {
        auto* const item = target->items[static_cast<std::size_t>(index)].get();
        auto const should_select = index == selection;
        if (should_select != item->selected) {
            item->selected = should_select;
            changed = true;
        }
    }
    if (has_flag(target->flags, ListFlag::remembers_anchor)) {
        target->anchor_index = selection;
    }
    if (changed) {
        target->selection_changed = true;
    }
    target->layout();
    popup->show();
}

bool ComboBoxView::list_event(GUIObject* source, ObjectEventData const* data) {
    if (list.get() != source) {
        return false;
    }
    auto const type = static_cast<ViewEvent>(data->type);
    if (type != ViewEvent::selection_confirmed && type != ViewEvent::item_primary_clicked && type != ViewEvent::item_double_clicked) {
        return false;
    }
    if (!popup_is_open(popup.get())) {
        return false;
    }
    auto const by_pointer = opened_by_pointer;
    popup->hide();
    opened_by_pointer = false;
    knob->pressed = false;
    auto const focus = [this, by_pointer] {
        if (by_pointer) {
            focus_on_click();
            return;
        }
        set_focused(true);
    };
    switch (type) {
    case ViewEvent::selection_confirmed:
        invalidate_area(nullptr);
        focus();
        return true;
    case ViewEvent::item_primary_clicked:
        invalidate_area(nullptr);
        focus();
        select_item(list->selected_index(), true);
        return true;
    default:
        invalidate_area(nullptr);
        focus();
        select_item(data->argument, true);
        return true;
    }
}

bool ComboBoxView::popup_event(Window* source, WindowEvent type, std::int32_t argument, Variant const*, Variant const* second) {
    if (popup.get() != source) {
        return false;
    }
    if (type == WindowEvent::input) {
        if (static_cast<EventType>(argument) != EventType::mouse_button || !source->shown) {
            return false;
        }
        ASSERT(std::holds_alternative<void const*>(*second));
        auto const* const input = static_cast<PointerInput const*>(std::get<void const*>(*second));
        auto const& area = source->rect;
        auto const& point = input->point;
        if (point.x >= area.x && point.x < area.x + area.width && point.y >= area.y && point.y < area.y + area.height) {
            return false;
        }
        source->hide();
        opened_by_pointer = false;
        knob->pressed = false;
        invalidate_area(nullptr);
        return true;
    }
    if (type != WindowEvent::mouse_exited) {
        return false;
    }
    auto changed = false;
    for (auto const& item : list->items) {
        if (item->selected) {
            item->selected = false;
            changed = true;
        }
    }
    if (has_flag(list->flags, ListFlag::remembers_anchor)) {
        list->anchor_index = -1;
    }
    if (changed) {
        list->selection_changed = true;
    }
    list->layout();
    list->invalidate_area(nullptr);
    return false;
}

bool ComboBoxView::accepts_focus() {
    return is_enabled();
}

bool ComboBoxView::is_in_state(std::int32_t state) const {
    switch (static_cast<State>(state)) {
    case State::enabled:
        if (!knob->enabled) {
            return false;
        }
        return is_application_active();
    case State::disabled:
        if (!knob->enabled) {
            return true;
        }
        return !is_application_active();
    default:
        return View::is_in_state(state);
    }
}

bool ComboBoxView::key_down(KeyCode key, std::int32_t, KeyAction action) {
    if (key != KeyCode::space) {
        return false;
    }
    if (!is_enabled()) {
        return false;
    }
    if (!has_focus()) {
        return false;
    }
    if (action == KeyAction::pressed && !popup->shown) {
        open_list(false);
    }
    return true;
}

bool ComboBoxView::navigate(NavigationEvent const* event) {
    if (event->command != NavigationCommand::select || event->pressed != NavigationPressState::pressed) {
        return false;
    }
    if (!is_enabled()) {
        return false;
    }
    if (!has_focus()) {
        return false;
    }
    if (popup->shown) {
        return false;
    }
    open_list(false);
    return true;
}

char const* ComboBoxView::skin_class_name() const {
    return "comboboxView";
}

ComboBoxView* ComboBoxView::as_combo_box_view() {
    return this;
}
}
