#include "nolimits/control_panel_button_view.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui.hpp"
#include "nolimits/control_panel_view.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
namespace {
char const* button_style_prefix(ControlPanelButtonStyle button_style) {
    if (button_style == ControlPanelButtonStyle::button2) {
        return "button2_";
    }
    if (button_style == ControlPanelButtonStyle::button3) {
        return "button3_";
    }
    if (button_style == ControlPanelButtonStyle::button4) {
        return "button4_";
    }
    return "button1_";
}

char const* color_prefix(ControlPanelColor color) {
    if (color == ControlPanelColor::green) {
        return "green_";
    }
    if (color == ControlPanelColor::blue) {
        return "blue_";
    }
    if (color == ControlPanelColor::orange) {
        return "orange_";
    }
    return "red_";
}
}

void ControlPanelButtonView::load_button_image(engine::JobState* job, engine::FilePath& path, char const* prefix, char const* suffix, std::int32_t value) {
    {
        engine::FilePath replacement("base:data/coaster/controlpanel/rendered");
        path.assign_moved(replacement);
    }
    path.append_component(prefix);
    path.append(suffix);
    load_image(*job, path, value);
}

ControlPanelButtonView::ControlPanelButtonView(engine::JobState* job, engine::RefObject* event_callback, std::string const& identifier,
                                                   engine::gui::BitmapLoader* bitmap_loader, ControlPanelButtonStyle button_style, ControlPanelColor color,
                                                   bool has_off_up_image, bool has_off_down_image, bool has_on_up_image, bool has_on_down_image) {
    set_mouse_events(true);
    set_fix_alpha(true);
    std::string prefix = button_style_prefix(button_style);
    prefix += color_prefix(color);
    engine::FilePath path;
    set_event_callback_object(event_callback);
    set_identifier_string(identifier);
    set_bitmap_loader(bitmap_loader);
    set_hand_cursor(true);
    reserve_images(static_cast<std::size_t>(has_off_up_image) + static_cast<std::size_t>(has_off_down_image) +
                                  static_cast<std::size_t>(has_on_up_image) + static_cast<std::size_t>(has_on_down_image));
    if (has_off_up_image) {
        load_button_image(job, path, prefix.data(), "off_up.png", 0);
    }
    if (has_off_down_image) {
        load_button_image(job, path, prefix.data(), "off_down.png", 1);
    }
    if (has_on_up_image) {
        load_button_image(job, path, prefix.data(), "on_up.png", 2);
    }
    if (has_on_down_image) {
        load_button_image(job, path, prefix.data(), "on_down.png", 3);
    }
    flags = flags & ~static_cast<std::uint32_t>(engine::gui::ViewFlag::focusable);
}

bool ControlPanelButtonView::accepts_focus() {
    return is_enabled();
}

bool ControlPanelButtonView::key_down(engine::KeyCode key, std::int32_t, engine::KeyAction action) {
    if (key == engine::KeyCode::space && action == engine::KeyAction::pressed) {
        press(true);
    }
    return key == engine::KeyCode::space;
}

void ControlPanelButtonView::paint(engine::gui::Graphics* graphics) {
    paint_focus_frame(*this, graphics);
}

bool ControlPanelButtonView::navigate(engine::gui::NavigationEvent const* event) {
    auto const command = event->command;
    if (command == engine::gui::NavigationCommand::select && event->pressed == engine::gui::NavigationPressState::pressed) {
        press(true);
    }
    return command == engine::gui::NavigationCommand::select;
}
}
