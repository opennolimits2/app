#include "nolimits/controller_mapping.hpp"

#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/gui/label_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/gui.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_command.hpp"
#include "nolimits/external_ride_camera.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/script_camera.hpp"

#include <cstddef>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr std::size_t NAME_BUFFER_SIZE = 100;

using ControllerMappingEntries = std::vector<ControllerMappingEntry>;

}

void add_controller_mapping_entry(bool const* dark, ControllerMappingEntries* entries, char const* label, ControllerAction action) {
    ControllerMappingEntry entry;
    entry.action = action;
    if (action == ControllerAction::none) {
        entry.binding.path.clear();
        entry.binding.text.clear();
    } else {
        auto glyph = action_glyph(input_activity(), action, *dark);
        entry.binding.path = std::move(glyph.path.text);
        entry.binding.text = std::move(glyph.text);
    }
    if (label != nullptr) {
        entry.name.assign(label);
    }
    entries->push_back(entry);
}

void Play::fill_controller_mapping_list(engine::gui::Window* window, char const* prefix, char const* view_name, ControllerMappingEntries const* entries) {
    auto container = window->find_view(view_name);
    if (container.get() == nullptr) {
        return;
    }
    char image_name[NAME_BUFFER_SIZE];
    char label_name[NAME_BUFFER_SIZE];
    auto const count = entries->size();
    for (std::size_t index = count;;) {
        std::snprintf(image_name, NAME_BUFFER_SIZE, "%s%zu.image", prefix, index);
        std::snprintf(label_name, NAME_BUFFER_SIZE, "%s%zu.label", prefix, index);
        auto image = window->find_image_view(image_name);
        if (image.get() != nullptr) {
            container->remove_child_view(image.get());
        }
        auto label = window->find_label_view(label_name);
        if (label.get() != nullptr) {
            container->remove_child_view(label.get());
            ++index;
            continue;
        }
        if (image.get() == nullptr) {
            break;
        }
        ++index;
    }
    std::int32_t widest = 0;
    std::int32_t tallest = 0;
    if (!entries->empty()) {
        auto const gui_scale = engine::gui::scale();
        auto const padding = engine::saturating_truncation(std::ceil(gui_scale * 10.0f));
        auto const icon_size = engine::saturating_truncation(std::ceil(gui_scale * 32.0f));
        auto const label_x = engine::saturating_truncation(std::ceil(gui_scale * 60.0f));
        auto const row_step = engine::saturating_truncation(std::ceil(gui_scale * 45.0f));
        auto const label_y = engine::saturating_truncation(std::ceil(gui_scale * 20.0f));
        auto const rows = count > 1 ? count : 1;
        std::int32_t row_y = 0;
        for (std::size_t index = 0; index != rows; ++index) {
            std::snprintf(image_name, NAME_BUFFER_SIZE, "%s%zu.image", prefix, index);
            std::snprintf(label_name, NAME_BUFFER_SIZE, "%s%zu.label", prefix, index);
            auto const& entry = (*entries)[index];
            auto image = window->find_image_view(image_name);
            if (image.get() == nullptr) {
                std::uint32_t const flags = 0;
                image = engine::gui::create_image_view(flags);
                engine::gui::set_rect(*image, {.x = padding, .y = padding + row_y, .width = icon_size, .height = icon_size});
                container->add_child(image.get());
            }
            auto label = window->find_label_view(label_name);
            if (label.get() == nullptr) {
                label = engine::gui::create_label_view();
                engine::gui::set_rect(*label, {.x = label_x,
                                                 .y = label_y + row_y,
                                                 .width = label->rect.width,
                                                 .height = label->rect.height});
                container->add_child(label.get());
            }
            image->set_string_value_checked(entry.binding.path.c_str());
            label->set_text(entry.name.c_str());
            auto const& image_rect = image->rect;
            auto const& label_rect = label->rect;
            auto const image_right = image_rect.width + padding + image_rect.x;
            auto const wider = widest > image_right ? widest : image_right;
            auto const label_right = label_rect.width + padding + label_rect.x;
            widest = wider > label_right ? wider : label_right;
            auto const image_bottom = image_rect.y + padding + image_rect.height;
            auto const lower = tallest > image_bottom ? tallest : image_bottom;
            auto const label_bottom = label_rect.y + padding + label_rect.height;
            tallest = lower > label_bottom ? lower : label_bottom;
            row_y += row_step;
        }
    }
    container->set_preferred_size(widest, tallest);
}

void Play::build_controller_mapping_window() {
    auto* controller_window = controller_mapping_panel.get();
    if (controller_window == nullptr && controller_mapping_overview_panel == nullptr) {
        return;
    }
    auto const head_mounted = head_mounted_mode();
    char const* jump_text = "Jump/Up";
    char const* crouch_text = "Crouch/Down";
    char const* action_text = "Action";
    char const* seat_text = "Change Seat";
    char const* train_text = "Change Train";
    char const* car_text = "Change Car";
    if (auto* const camera = nearest_script_camera.get(); camera != nullptr) {
        for (auto const& hint : camera->hints) {
            auto const* const text = hint.text.c_str();
            switch (hint.command_identifier) {
            case PlayCommand::fly_up:
                jump_text = text;
                break;
            case PlayCommand::fly_down:
                crouch_text = text;
                break;
            case PlayCommand::next_train:
                train_text = text;
                break;
            case PlayCommand::next_car:
                car_text = text;
                break;
            case PlayCommand::next_seat:
                seat_text = text;
                break;
            case PlayCommand::action:
                action_text = text;
                break;
            default:
                break;
            }
        }
    }
    if (auto* const window = controller_mapping_overview_panel.get(); window != nullptr) {
        auto const dark = engine::gui::is_dark_skin();
        ControllerMappingEntries menu_entries;
        ControllerMappingEntries play_entries;
        ControllerMappingEntries common_entries;
        add_controller_mapping_entry(&dark, &play_entries, "Show Menu", ControllerAction::action_menu);
        add_controller_mapping_entry(&dark, &play_entries, "Change View Mode", ControllerAction::change_view_mode);
        add_controller_mapping_entry(&dark, &play_entries, "Enter/Exit Ride", ControllerAction::change_view_type);
        add_controller_mapping_entry(&dark, &play_entries, train_text, ControllerAction::next_train);
        add_controller_mapping_entry(&dark, &play_entries, car_text, ControllerAction::next_car);
        add_controller_mapping_entry(&dark, &play_entries, seat_text, ControllerAction::next_seat);
        add_controller_mapping_entry(&dark, &play_entries, action_text, ControllerAction::action);
        add_controller_mapping_entry(&dark, &play_entries, jump_text, ControllerAction::fly_up);
        add_controller_mapping_entry(&dark, &play_entries, crouch_text, ControllerAction::fly_down);
        add_controller_mapping_entry(&dark, &play_entries, "Recenter VR", ControllerAction::recenter);
        add_controller_mapping_entry(&dark, &play_entries, "Show Quick Help", ControllerAction::controller_mapping);
        add_controller_mapping_entry(&dark, &play_entries, "Show/HideCursor", ControllerAction::cursor_toggle);
        add_controller_mapping_entry(&dark, &play_entries, "Move", ControllerAction::movement_axes);
        add_controller_mapping_entry(&dark, &play_entries, "Camera", ControllerAction::look_axes);
        add_controller_mapping_entry(&dark, &menu_entries, "Show Menu", ControllerAction::action_menu);
        add_controller_mapping_entry(&dark, &menu_entries, "Menu Accept", ControllerAction::menu_accept);
        add_controller_mapping_entry(&dark, &menu_entries, "Menu Cancel", ControllerAction::menu_cancel);
        add_controller_mapping_entry(&dark, &menu_entries, "Menu Option", ControllerAction::menu_option);
        add_controller_mapping_entry(&dark, &menu_entries, "Menu Previous", ControllerAction::menu_previous);
        add_controller_mapping_entry(&dark, &menu_entries, "Menu Next", ControllerAction::menu_next);
        add_controller_mapping_entry(&dark, &menu_entries, "Menu Up", ControllerAction::menu_up);
        add_controller_mapping_entry(&dark, &menu_entries, "Menu Down", ControllerAction::menu_down);
        add_controller_mapping_entry(&dark, &menu_entries, "Menu Left", ControllerAction::menu_left);
        add_controller_mapping_entry(&dark, &menu_entries, "Menu Right", ControllerAction::menu_right);
        add_controller_mapping_entry(&dark, &menu_entries, "Recenter VR", ControllerAction::recenter);
        add_controller_mapping_entry(&dark, &menu_entries, "Show Quick Help", ControllerAction::controller_mapping);
        add_controller_mapping_entry(&dark, &menu_entries, "Show/HideCursor", ControllerAction::cursor_toggle);
        for (auto menu_count = menu_entries.size(); menu_count != 0; --menu_count) {
            for (auto play_count = play_entries.size(); play_count != 0; --play_count) {
                auto const& menu_entry = menu_entries[menu_count - 1];
                auto const& play_entry = play_entries[play_count - 1];
                if (menu_entry.action != play_entry.action) {
                    continue;
                }
                if (menu_entry.name != play_entry.name) {
                    continue;
                }
                if (menu_entry.binding.path != play_entry.binding.path || menu_entry.binding.text != play_entry.binding.text) {
                    continue;
                }
                common_entries.insert(common_entries.begin(), menu_entry);
                menu_entries.erase(menu_entries.begin() + static_cast<std::ptrdiff_t>(menu_count - 1));
                play_entries.erase(play_entries.begin() + static_cast<std::ptrdiff_t>(play_count - 1));
                break;
            }
        }
        fill_controller_mapping_list(window, "p", "play.view", &play_entries);
        fill_controller_mapping_list(window, "m", "menu.view", &menu_entries);
        fill_controller_mapping_list(window, "c", "common.view", &common_entries);
        controller_window = controller_mapping_panel.get();
    }
    if (controller_window == nullptr) {
        return;
    }
    auto const head_mounted_visible = head_mounted != 0;
    controller_window->set_view_visible("thumb_button_right.label", head_mounted_visible);
    controller_window->set_view_visible("thumb_button_right", head_mounted_visible);
    if (head_mounted != 0) {
        controller_window->set_view_text("thumb_button_right.label", "Recenter VR");
        controller_window->set_view_visible("thumb_button_left.label", false);
        controller_window->set_view_visible("thumb_button_left", false);
    } else {
        controller_window->set_view_visible("thumb_button_left.label", true);
        controller_window->set_view_visible("thumb_button_left", true);
        controller_window->set_view_text("thumb_button_left.label", "Show Cursor");
    }
    controller_window->set_view_text("start.label", "Show Menu");
    controller_window->set_view_text("back.label", "Controller Mapping");
    controller_window->set_view_text("dpad_down.label", car_text);
    controller_window->set_view_text("dpad_right.label", train_text);
    controller_window->set_view_text("dpad_left.label", seat_text);
    controller_window->set_view_text("x.label", jump_text);
    controller_window->set_view_text("a.label", action_text);
    controller_window->set_view_text("b.label", crouch_text);
}
}
