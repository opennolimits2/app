#include "engine/gui/pop_up_menu.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_event_callback.hpp"
#include "engine/gui/gui_menu_view.hpp"
#include "engine/gui/gui_modal.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_pointer_state.hpp"
#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/gui/gui_rect_element_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/renderer.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace engine::gui {
namespace {
constexpr std::int32_t SUBMENU_DELAY_MILLISECONDS = 0x1f5;

constexpr auto pop_up_style = WindowStyle::popup_menu | WindowStyle::input_filter | WindowStyle::topmost;

constexpr auto pop_up_wide_style = WindowStyle::menu_bar | WindowStyle::input_filter | WindowStyle::topmost;

constexpr std::int32_t MINIMUM_SCREEN_EXTENT = 70;

constexpr std::int32_t SCREEN_MARGIN = 20;

constexpr std::int32_t SCREEN_EDGE_GAP = 3;

constexpr float SUBMENU_OVERLAP = -2.0f;

constexpr float ENLARGED_FACTOR = 2.5f;

constexpr std::int32_t PLACEMENT_POSITION = 1;

constexpr std::int32_t PLACEMENT_CENTER = 2;

void select_only(MenuItemMenu* menu, std::int32_t index) {
    for (std::size_t position = 0; position < menu->items.size(); ++position) {
        menu->items[position]->selected = static_cast<std::int32_t>(position) == index;
    }
}
}

MenuItem* PopUpMenu::item_at(std::int32_t index) const {
    return menu->items[static_cast<std::size_t>(index)].get();
}

void PopUpMenu::request_left() {
    if (owner != nullptr) {
        owner->open_previous_menu();
    }
}

void PopUpMenu::request_right() {
    if (owner != nullptr) {
        owner->open_next_menu();
    }
}

void PopUpMenu::close_open_submenu() {
    if (child == nullptr) {
        return;
    }
    submenu_close_pending = false;
    hover_submenu_index = -1;
    if (open_submenu_index == -1) {
        return;
    }
    requested_submenu_index = -1;
    child->finish(-1, false);
}

Size PopUpMenu::fit_to_screen(Point& position) const {
    auto const& screen = *screen_size();
    auto const maximum_width = std::max(screen.width, MINIMUM_SCREEN_EXTENT) - SCREEN_MARGIN;
    auto const maximum_height = std::max(screen.height, MINIMUM_SCREEN_EXTENT) - SCREEN_MARGIN;
    auto size = scroll_view->preferred_size;
    size.width = std::min(size.width, maximum_width);
    size.height = std::min(size.height, maximum_height);
    if (position.x + size.width > screen.width) {
        position.x = std::max(screen.width + position.x - (position.x + size.width) - SCREEN_EDGE_GAP, 0);
    } else if (position.x < 0) {
        position.x = 0;
    }
    if (position.y + size.height > screen.height) {
        position.y = std::max(screen.height + position.y - (position.y + size.height) - SCREEN_EDGE_GAP, 0);
    } else if (position.y < 0) {
        position.y = 0;
    }
    return size;
}

PopUpMenu::PopUpMenu(MenuItemMenu* shown_menu, PopUpMenuCallback* callback_owner, PopUpMenuOptions const& options)
    : menu(IntrusivePointer<MenuItemMenu>::retained(shown_menu)) {
    activates_disabled_items = options.activates_disabled_items;
    opened_by_controller = options.opened_by_controller;
    auto style = options.wide ? pop_up_wide_style : pop_up_style;
    if (!options.focused) {
        style |= WindowStyle::without_fading;
    }
    menu->pop_up = this;
    owner = callback_owner;
    selected_index = -1;
    requested_submenu_index = -1;
    open_submenu_index = -1;
    hover_time = 0;
    open_time = 0;
    submenu_close_pending = false;
    leave_time = 0;
    hover_submenu_index = -1;
    dismissed = false;
    enlarged = false;
    window = create_window(&style);
    window->set_fires_update_events(true);
    view = create_menu_view(menu.get(), options.submenu);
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
    view->set_attachment(attachment);
    scroll_view = create_scroll_view();
    scroll_view->set_attachment(attachment);
    auto* const content = window->content_view_object();
    {
        auto const added = IntrusivePointer<View>::retained(scroll_view.get());
        content->add_child_view(&added);
    }
    {
        auto const added = IntrusivePointer<View>::retained(view.get());
        scroll_view->add_child_view(&added);
    }
    IntrusivePointer<RefObject> const object_callback{new ObjectEventCallbackMemberImpl<PopUpMenu>(this, &PopUpMenu::handle_object_event)};
    view->set_event_callback_object(object_callback.get());
    IntrusivePointer<RefObject> const window_callback{new WindowEventCallbackImpl<PopUpMenu>(this, &PopUpMenu::handle_window_event)};
    auto* const window_callback_object = window_callback.get();
    window->set_event_callback(&window_callback_object);
}

PopUpMenu::~PopUpMenu() {
    window->set_fires_update_events(false);
    child.reset();
    menu->pop_up = nullptr;
}

void PopUpMenu::finish(std::int32_t index, bool is_dismissed) {
    if (child != nullptr) {
        open_submenu(-1, -1, false);
    }
    auto const count = static_cast<std::int32_t>(menu->items.size());
    if (index < -1 || count <= index) {
        index = -1;
    }
    selected_index = index;
    dismissed = is_dismissed;
    select_only(menu.get(), index);
    IntrusivePointer<MenuItem> chosen;
    if (index != -1) {
        chosen = IntrusivePointer<MenuItem>::retained(item_at(index));
    }
    window->hide();
    if (owner != nullptr && chosen != nullptr) {
        owner->remember_activated_item(chosen.get());
    }
}

void PopUpMenu::open_submenu(std::int32_t index, std::int32_t first_selection, bool by_controller) {
    submenu_close_pending = false;
    hover_submenu_index = -1;
    if (open_submenu_index == index) {
        return;
    }
    requested_submenu_index = index;
    if (open_submenu_index != -1) {
        if (child != nullptr) {
            child->finish(-1, false);
        }
        return;
    }
    if (index == -1) {
        return;
    }
    auto selection = first_selection;
    auto next_index = index;
    for (;;) {
        auto item = IntrusivePointer<MenuItem>::retained(item_at(next_index));
        auto submenu = IntrusivePointer<MenuItemMenu>::retained(item->as_menu_item_menu());
        if (submenu.get() == nullptr || static_cast<std::uint32_t>(submenu->items.size()) == 0) {
            return;
        }
        item.reset();
        Rect rectangle;
        view->item_screen_rect(requested_submenu_index, &rectangle);
        Point position;
        position.x = static_cast<std::int32_t>(scale() * SUBMENU_OVERLAP + static_cast<float>(rectangle.width + rectangle.x));
        position.y = static_cast<std::int32_t>(scale() * SUBMENU_OVERLAP + static_cast<float>(rectangle.y));
        open_submenu_index = std::exchange(requested_submenu_index, -1);
        auto const submenu_count = static_cast<std::int32_t>(submenu->items.size());
        if (submenu_count == 0) {
            open_submenu_index = -1;
            view->set_focused(true);
        } else {
            auto clamped = std::min(selection, submenu_count - 1);
            clamped = selection > 0 ? clamped : 0;
            selection = selection == -1 ? -1 : clamped;
            select_only(submenu.get(), selection);
            child = std::make_unique<PopUpMenu>(submenu.get(), owner,
                                                PopUpMenuOptions{
                                                    .activates_disabled_items = activates_disabled_items,
                                                    .submenu = true,
                                                    .opened_by_controller = by_controller,
                                                });
            child->parent = this;
            if (enlarged && !child->enlarged) {
                child->enlarged = true;
                auto insets = child->view->item_insets;
                auto const larger = static_cast<std::int32_t>(static_cast<float>(insets.bottom > insets.top ? insets.bottom : insets.top) * ENLARGED_FACTOR);
                insets.bottom = larger;
                insets.top = larger;
                child->view->set_item_insets(&insets);
            }
            child->show(PLACEMENT_POSITION, &position);
            auto const child_dismissed = child->dismissed;
            child->parent = nullptr;
            child.reset();
            open_submenu_index = -1;
            if (child_dismissed) {
                finish(-1, true);
            } else {
                view->set_focused(true);
            }
        }
        if (requested_submenu_index == -1) {
            return;
        }
        next_index = requested_submenu_index;
    }
}

void PopUpMenu::enlarge() {
    if (enlarged) {
        return;
    }
    enlarged = true;
    auto insets = view->item_insets;
    auto const larger = static_cast<std::int32_t>(static_cast<float>(insets.bottom > insets.top ? insets.bottom : insets.top) * ENLARGED_FACTOR);
    insets.top = larger;
    insets.bottom = larger;
    view->set_item_insets(&insets);
}

std::int32_t PopUpMenu::show(std::int32_t placement, Point const* position) {
    open_time = static_cast<std::uint32_t>(System::milliseconds());
    selected_index = menu->selected_index();
    Point origin;
    if (placement == PLACEMENT_POSITION) {
        if (position != nullptr) {
            origin = *position;
        }
    } else if (placement != PLACEMENT_CENTER) {
        auto const pointer = GuiPointerState::current_position();
        auto const factor = scale();
        origin.x = static_cast<std::int32_t>(factor * -3.0f + static_cast<float>(pointer.x));
        origin.y = static_cast<std::int32_t>(factor * 5.0f + static_cast<float>(pointer.y));
    }
    auto size = fit_to_screen(origin);
    window->set_content_rect(&origin, size.width, size.height);
    size = fit_to_screen(origin);
    if (placement == PLACEMENT_CENTER) {
        auto const& screen = *screen_size();
        origin.x = (screen.width - window->rect.width) / 2;
        origin.y = (screen.height - window->rect.height) / 2;
        size = fit_to_screen(origin);
    }
    window->set_content_rect(&origin, size.width, size.height);
    window->show();
    if (opened_by_controller && selected_index != -1) {
        view->set_focused(true);
        warp_pointer_to_focus_view();
    }
    auto const renders_frames = modal_loop_renders_frames();
    auto const wait = !renders_frames;
    auto closed = false;
    do {
        if (engine::process_messages(wait) && !closed) {
            closed = true;
            finish(-1, true);
        }
        if (renders_frames) {
            engine::Renderer::trigger_pending_frame();
        }
    } while (window->requests_repaint);
    if (closed) {
        renderer_post_close_request();
    }
    if (stays_open || selected_index == -1) {
        return selected_index;
    }
    auto* const chosen = item_at(selected_index);
    if (chosen != nullptr) {
        auto const held = IntrusivePointer<MenuItem>::retained(chosen);
        if (chosen->action) {
            chosen->action();
        }
    }
    return selected_index;
}

bool PopUpMenu::handle_object_event(GUIObject* source, ObjectEventData const* data) {
    if (view.get() != source) {
        return false;
    }
    switch (static_cast<ViewEvent>(data->type)) {
    case ViewEvent::menu_item_activated: {
        if (!window->shown) {
            return false;
        }
        auto const index = data->argument;
        auto const count = static_cast<std::int32_t>(menu->items.size());
        if (index >= 0 && index < count && item_at(index) != nullptr) {
            auto* const item = item_at(index);
            if (item->enabled && item->has_submenu_items()) {
                ASSERT(std::holds_alternative<std::int32_t>(data->first));
                auto const activation = std::get<std::int32_t>(data->first);
                open_submenu(index, (activation & MENU_ACTIVATION_SELECT_FIRST) != 0 ? 0 : -1, (activation & MENU_ACTIVATION_BY_CONTROLLER) != 0);
                return true;
            }
        }
        if (index >= 0) {
            if (index >= count) {
                return true;
            }
            auto* const item = item_at(index);
            if (item->separator) {
                return true;
            }
            if (!item->enabled) {
                if (!activates_disabled_items || item->disabled_message.narrow.empty()) {
                    return true;
                }
            }
            if (!stays_open) {
                finish(index, true);
                return true;
            }
            if (item->action) {
                item->action();
            }
            if (owner != nullptr) {
                owner->remember_activated_item(item);
            }
            if (item_activated) {
                item_activated(index, item);
            }
            view->update_layout();
            return true;
        }
        if (index == -1) {
            finish(-1, true);
        }
        return true;
    }
    case ViewEvent::menu_item_highlighted: {
        if (!window->shown) {
            return false;
        }
        if (parent != nullptr) {
            parent->view->set_highlighted_selectable(parent->open_submenu_index);
        }
        auto const index = data->argument;
        if (index < 0 || index >= static_cast<std::int32_t>(menu->items.size())) {
            return true;
        }
        auto* const item = item_at(index);
        if (item == nullptr || !item->enabled) {
            return true;
        }
        if (item->has_submenu_items()) {
            return true;
        }
        if (child == nullptr || submenu_close_pending) {
            return true;
        }
        submenu_close_pending = true;
        leave_time = static_cast<std::uint32_t>(System::milliseconds());
        return true;
    }
    case ViewEvent::menu_item_hovered: {
        if (!window->shown) {
            return false;
        }
        auto const index = data->argument;
        if (index < 0 || index >= static_cast<std::int32_t>(menu->items.size())) {
            return false;
        }
        auto* const item = item_at(index);
        if (item == nullptr || !item->enabled || !item->has_submenu_items()) {
            return false;
        }
        hover_submenu_index = data->argument;
        hover_time = static_cast<std::uint32_t>(System::milliseconds());
        submenu_close_pending = false;
        return false;
    }
    case ViewEvent::menu_left: {
        if (parent == nullptr) {
            request_left();
            return false;
        }
        close_open_submenu();
        selected_index = -1;
        dismissed = false;
        select_only(menu.get(), -1);
        window->hide();
        return true;
    }
    case ViewEvent::menu_right:
        request_right();
        return false;
    case ViewEvent::menu_cancelled:
        close_open_submenu();
        selected_index = -1;
        dismissed = parent == nullptr;
        select_only(menu.get(), -1);
        window->hide();
        return true;
    default:
        return false;
    }
}

bool PopUpMenu::handle_window_event(Window* source, WindowEvent type, std::int32_t argument, Variant const*, Variant const* second) {
    if (window.get() != source) {
        return false;
    }
    switch (type) {
    case WindowEvent::update: {
        if (hover_submenu_index == -1) {
            if (!submenu_close_pending || child == nullptr) {
                return false;
            }
            if (static_cast<std::uint32_t>(System::milliseconds()) - leave_time < static_cast<std::uint32_t>(SUBMENU_DELAY_MILLISECONDS)) {
                return false;
            }
            submenu_close_pending = false;
            open_submenu(-1, -1, false);
            return false;
        }
        if (static_cast<std::uint32_t>(System::milliseconds()) - hover_time < static_cast<std::uint32_t>(SUBMENU_DELAY_MILLISECONDS)) {
            return false;
        }
        auto const index = std::exchange(hover_submenu_index, -1);
        if (index < 0 || index >= static_cast<std::int32_t>(menu->items.size())) {
            open_submenu(-1, -1, false);
            return false;
        }
        auto* const item = item_at(index);
        if (item == nullptr || !item->enabled) {
            open_submenu(-1, -1, false);
            return false;
        }
        auto* const submenu = item->as_menu_item_menu();
        if (submenu == nullptr) {
            return false;
        }
        if (static_cast<std::int32_t>(submenu->items.size()) < 1 || !item->selected) {
            return false;
        }
        open_submenu(index, -1, false);
        return false;
    }
    case WindowEvent::mouse_exited:
        if (child != nullptr || hover_submenu_index != -1) {
            return false;
        }
        view->clear_highlight();
        return false;
    case WindowEvent::input: {
        if (static_cast<EventType>(argument) != EventType::mouse_button || !source->shown) {
            return false;
        }
        ASSERT(std::holds_alternative<void const*>(*second));
        auto const* const input = static_cast<PointerInput const*>(std::get<void const*>(*second));
        if (!input->pressed) {
            return false;
        }
        auto const point = input->point;
        auto const& own_rect = source->rect;
        if (point.x >= own_rect.x && point.x < own_rect.x + own_rect.width && point.y >= own_rect.y && point.y < own_rect.y + own_rect.height) {
            return false;
        }
        if (parent == nullptr) {
            finish(-1, true);
            return false;
        }
        auto* const parent_window = parent->window.get();
        if (!parent_window->rect.contains(point)) {
            finish(-1, true);
            return false;
        }
        Point local;
        parent_window->screen_to_view(parent->view.get(), &point, &local);
        if (parent->view->item_index_at(&local) != parent->open_submenu_index) {
            finish(-1, true);
            return false;
        }
        return true;
    }
    case WindowEvent::cancelled: {
        if (!source->shown) {
            return false;
        }
        close_open_submenu();
        selected_index = -1;
        dismissed = true;
        select_only(menu.get(), -1);
        window->hide();
        return false;
    }
    default:
        return false;
    }
}
}
