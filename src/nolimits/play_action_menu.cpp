#include "nolimits/play_views.hpp"

#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/pop_up_menu.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/new_setup_panel.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/virtual_reality_dialog.hpp"

#include <cstdint>

namespace nolimits {

namespace {

constexpr std::int32_t NO_ITEM = -1;
constexpr std::uint8_t gui_mouse_mode_cursor = 2;

using engine::gui::PopUpMenu;

}

namespace {

bool head_mounted_input_available() {
    if (!head_mounted_mode()) {
        return false;
    }
    return head_mounted_pointer_active || controller_input_active;
}

}

PlayInputScope::PlayInputScope(Play* owner, PlayInputScopeType scope_type, PopUpMenu* menu, bool disables_action_menu) {
    type = scope_type;
    pop_up = menu;
    next = owner->active_scope;
    play = owner;
    owner->active_scope = this;
    mouse_mode_replaced = head_mounted_input_available();
    saved_input_enabled = owner->input_enabled;
    owner->input_enabled.movement = false;
    if (disables_action_menu) {
        owner->input_enabled.action_menu = false;
    }
    saved_input_scope_active = owner->input_scope_active;
    saved_cursor_shown = owner->cursor_shown;
    owner->cursor_shown = true;
    owner->input_scope_active = true;
    saved_mouse_mode = gui_mouse_mode();
    if (mouse_mode_replaced) {
        saved_mouse_mode = set_gui_mouse_mode(gui_mouse_mode_cursor);
    }
}

PlayCommandResult Play::open_action_menu(ActionMenuSource source) {
    for (auto* scope = active_scope; scope != nullptr; scope = scope->next) {
        if (scope->type == PlayInputScopeType::menu && scope->pop_up != nullptr) {
            scope->pop_up->finish(-1, true);
            return PlayCommandResult::ignored;
        }
    }
    auto* const views = play_views_instance();
    if (views == nullptr) {
        return PlayCommandResult::ignored;
    }
    if (turn_gesture->turn_pending != PlayTurnState::idle) {
        return PlayCommandResult::ignored;
    }
    auto menu = engine::gui::create_menu_item_menu();
    auto const virtual_reality = head_mounted_mode();
    auto const virtual_reality_input = head_mounted_input_available();
    auto const riding = views->is_ride_view();
    std::int32_t enter_exit_index = NO_ITEM;
    std::int32_t change_view_index = NO_ITEM;
    std::int32_t fly_view_index = NO_ITEM;
    std::int32_t walk_view_index = NO_ITEM;
    std::int32_t next_car_index = NO_ITEM;
    std::int32_t next_train_index = NO_ITEM;
    std::int32_t next_seat_index = NO_ITEM;
    if (virtual_reality_input) {
        enter_exit_index = static_cast<std::int32_t>(menu->add_text_item("Enter/Exit Ride").index);
        if (views->is_walk_view()) {
            fly_view_index = static_cast<std::int32_t>(menu->add_text_item("Fly View").index);
        } else if (views->is_fly_view()) {
            walk_view_index = static_cast<std::int32_t>(menu->add_text_item("Walk View").index);
        } else if (views->is_ride_view()) {
            auto const* const current = mutable_settings();
            auto const added = menu->add_text_item("Change View");
            change_view_index = static_cast<std::int32_t>(added.index);
            enable_item(added, current->vr_comfort5 || current->vr_comfort6);
        }
        auto const next_car = menu->add_text_item("Next Car");
        next_car_index = static_cast<std::int32_t>(next_car.index);
        enable_item(next_car, riding);
        auto const next_train = menu->add_text_item("Next Train");
        next_train_index = static_cast<std::int32_t>(next_train.index);
        enable_item(next_train, riding);
        auto const next_seat = menu->add_text_item("Next Seat");
        next_seat_index = static_cast<std::int32_t>(next_seat.index);
        enable_item(next_seat, riding);
    }
    auto const next_coaster = menu->add_text_item("Next Coaster");
    enable_item(next_coaster, riding && rides.size() > 1);
    auto const nearest_panel = menu->add_text_item("Nearest Control Panel");
    std::int32_t virtual_reality_settings_index = NO_ITEM;
    if (virtual_reality) {
        virtual_reality_settings_index = static_cast<std::int32_t>(menu->add_text_item("VR Settings").index);
    }
    std::int32_t quick_help_index = NO_ITEM;
    std::int32_t help_index = NO_ITEM;
    if (!virtual_reality_input) {
        quick_help_index = static_cast<std::int32_t>(menu->add_text_item("Quick Help").index);
        help_index = static_cast<std::int32_t>(menu->add_text_item("Help").index);
    }
    auto const audio_volumes_index = static_cast<std::int32_t>(menu->add_text_item("Audio Volumes").index);
    menu->add_separator();
    auto submenu = engine::gui::create_menu_item_menu();
    submenu->set_text("Panels...");
    menu->add_item(submenu.get());
    auto simulation_panel = engine::gui::create_menu_item("Sim Panel");
    submenu->add_item(simulation_panel.get());
    auto debug_panel = engine::gui::create_menu_item("Debug Panel");
    submenu->add_item(debug_panel.get());
    auto ride_control_panel = engine::gui::create_menu_item("Ride Control Panel");
    submenu->add_item(ride_control_panel.get());
    auto ride_list_panel = engine::gui::create_menu_item("Ride List Panel");
    submenu->add_item(ride_list_panel.get());
    auto weather_panel = engine::gui::create_menu_item("Weather Panel");
    submenu->add_item(weather_panel.get());
    auto view_panel = engine::gui::create_menu_item("View Panel");
    submenu->add_item(view_panel.get());
    auto messages = engine::gui::create_menu_item("Messages");
    submenu->add_item(messages.get());
    menu->add_separator();
    auto const exit_index = static_cast<std::int32_t>(menu->add_text_item("Exit to Main Menu").index);
    std::int32_t exit_to_editor_index = NO_ITEM;
    if (editor_available) {
        exit_to_editor_index = static_cast<std::int32_t>(menu->add_text_item("Exit to Editor").index);
        menu->set_default_item(static_cast<std::uint32_t>(exit_to_editor_index));
    } else {
        menu->set_default_item(static_cast<std::uint32_t>(exit_index));
    }
    PopUpMenu pop_up(menu.get(), nullptr, {.focused = true, .opened_by_controller = source == ActionMenuSource::controller});
    if (head_mounted_mode()) {
        pop_up.enlarge();
    }
    auto const placement = source == ActionMenuSource::controller || head_mounted_mode() || !cursor_shown ? 2 : 0;
    std::int32_t choice;
    {
        PlayInputScope const scope{this, PlayInputScopeType::menu, &pop_up, false};
        choice = pop_up.show(placement, nullptr);
    }
    if (choice == -1) {
        if (simulation_panel->selected) {
            toggle_simulation_panel();
        } else if (debug_panel->selected) {
            toggle_debug_panel();
        } else if (ride_control_panel->selected) {
            toggle_ride_control_panel();
        } else if (ride_list_panel->selected) {
            toggle_ride_list_panel();
        } else if (weather_panel->selected) {
            toggle_weather_panel();
        } else if (view_panel->selected) {
            toggle_view_panel();
        } else if (messages->selected) {
            show_messages();
        }
    } else if (choice == quick_help_index) {
        show_quick_help_page(1);
    } else if (choice == help_index) {
        if (help_window_visible()) {
            close_help_window();
        } else {
            HelpBrowser::open_page("index.html");
            if (!head_mounted_mode() || (!controller_input_active && !head_mounted_pointer_active)) {
                cursor_shown = true;
            }
        }
    } else if (choice == enter_exit_index) {
        toggle_ride_view();
    } else if (choice == change_view_index) {
        cycle_view_mode();
    } else if (choice == fly_view_index) {
        if (auto* const current = play_views_instance(); current != nullptr) {
            current->switch_to_fly_view(nullptr, 0);
        }
    } else if (choice == walk_view_index) {
        if (auto* const current = play_views_instance(); current != nullptr) {
            current->switch_to_walk_view(nullptr, 0);
        }
    } else if (choice == next_car_index) {
        select_next_car();
    } else if (choice == next_train_index) {
        select_next_train();
    } else if (choice == next_seat_index) {
        select_next_seat();
    } else if (choice == static_cast<std::int32_t>(next_coaster.index)) {
        select_next_ride();
    } else if (choice == static_cast<std::int32_t>(nearest_panel.index)) {
        select_nearest_station();
    } else if (choice == exit_index || (exit_to_editor_index != NO_ITEM && choice == exit_to_editor_index)) {
        if (quick_help_window != nullptr && quick_help_window->shown && !quick_help_window->fading_out) {
            quick_help_window->hide();
            quick_help_page = -1;
        } else {
            exit_request = choice == exit_index ? PlayExitRequest::main_menu : PlayExitRequest::editor;
        }
        return PlayCommandResult::exiting;
    } else if (choice == virtual_reality_settings_index) {
        open_virtual_reality_settings();
    } else if (choice == audio_volumes_index) {
        show_audio_volumes();
    }
    return PlayCommandResult::ignored;
}

void Play::show_audio_volumes() {
    auto* const panel = NewSetupPanel::instance();
    panel->refresh_volumes();
    panel->show();
    if (!head_mounted_input_available()) {
        cursor_shown = true;
    }
}

}
