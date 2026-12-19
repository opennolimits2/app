#include "nolimits/ride_control_button.hpp"

#include "engine/system.hpp"
#include "engine/text_format.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/control_panel_button_view.hpp"
#include "nolimits/control_panel_layout.hpp"
#include "nolimits/control_panel_view.hpp"
#include "nolimits/main.hpp"
#include "nolimits/ride.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
void RideControlButton::set_lit(bool new_lit) {
    lit = new_lit;
    glowing = new_lit;
    press_flashing = false;
    glow_flashing = false;
    if (view == nullptr) {
        return;
    }
    show_image(view.get(), new_lit, new_lit || blink_lit);
}

void RideControlButton::set_blinking(bool new_blinking) {
    blinking = new_blinking;
    if (!new_blinking) {
        blink_lit = false;
    }
}

void RideControlButton::enable(bool enabled, char const* reason) {
    auto* current = view.get();
    if (current == nullptr) {
        return;
    }
    current->set_enabled(enabled);
    if (reason != nullptr) {
        current->set_disabled_message(reason);
    }
}

void RideControlButton::show_image(engine::gui::View* button_view, bool image_lit, bool image_glowing) {
    button_view->set_integer_value((image_glowing ? 2 : 0) | (image_lit ? 1 : 0));
}

void RideControlButton::apply_station_state(bool enabled, bool active) {
    if (view != nullptr) {
        view->set_enabled(enabled);
        glowing = active;
        if (view != nullptr) {
            auto const base = lit || press_flashing ? 1 : 0;
            auto const glow = active || glow_flashing || blink_lit ? 2 : 0;
            view->set_integer_value(glow | base);
        }
    } else {
        glowing = active;
    }
    blinking = enabled;
    if (!enabled) {
        blink_lit = false;
    }
}

void RideControlButton::flash_pressed() {
    auto const time = static_cast<std::uint32_t>(engine::System::milliseconds());
    press_flashing = true;
    glow_flashing = true;
    press_flash_start = time;
    glow_flash_start = time;
    if (view != nullptr) {
        view->set_integer_value(3);
    }
}

void RideControlButton::apply_mode(bool enabled, std::string const& reason, bool active, bool gate) {
    if (view != nullptr) {
        view->set_enabled(enabled);
        if (!reason.empty()) {
            view->set_disabled_message(reason.c_str());
        }
    }
    glowing = active;
    if (view != nullptr) {
        auto const base = lit || press_flashing ? 1 : 0;
        auto const glow = active || glow_flashing || blink_lit ? 2 : 0;
        view->set_integer_value(glow | base);
    }
    set_blinking(enabled && gate);
}

void RideControlButton::reset() {
    view.reset();
    press_flash_start = 0;
    glow_flash_start = 0;
    glow_flash_duration = 200;
    lit = false;
    glowing = false;
    press_flashing = false;
    glow_flashing = false;
    blinking = false;
}

void RideControlButton::place(engine::JobState* job, engine::RefObject* event_callback, engine::gui::View* container, ControlPanelLayout const* layout,
                              std::int32_t* cursor, std::size_t control_index, std::int32_t button_index, ControlPanelColor color, std::int32_t x,
                              engine::gui::BitmapLoader* bitmap_loader) {
    std::string identifier;
    engine::format_text(identifier, "%d.%d", static_cast<std::int32_t>(control_index), button_index);
    auto created = create(job, event_callback, identifier, bitmap_loader, ControlPanelButtonStyle::button1, color);
    engine::gui::Rect const area = {.x = x, .y = *cursor, .width = layout->row_height, .height = layout->row_height};
    auto* const created_view = created.get();
    engine::gui::set_rect(*created_view, area);
    container->add_child(created_view);
}

engine::IntrusivePointer<ControlPanelButtonView> RideControlButton::create(engine::JobState* job, engine::RefObject* event_callback,
                                                                       std::string const& identifier, engine::gui::BitmapLoader* bitmap_loader,
                                                                       ControlPanelButtonStyle button_style, ControlPanelColor color) {
    reset();
    auto* const created = new ControlPanelButtonView(job, event_callback, identifier, bitmap_loader, button_style, color, true, true, true, true);
    engine::gui::View* const replaced = created;
    view = engine::IntrusivePointer<engine::gui::View>::retained(replaced);
    return engine::IntrusivePointer<ControlPanelButtonView>(created);
}

void RideControlButton::install(engine::gui::Window* window, engine::JobState* job, engine::RefObject* event_callback, engine::RefObject* bitmap_loader,
                                std::size_t control_index, std::int32_t button_index, ControlPanelButtonStyle button_style, ControlPanelColor color,
                                char const* view_name) {
    engine::IntrusivePointer<ControlPanelButtonView> created;
    {
        std::string identifier;
        engine::format_text(identifier, "%d.%d", static_cast<std::int32_t>(control_index), button_index);
        created = create(job, event_callback, identifier, static_cast<engine::gui::BitmapLoader*>(bitmap_loader), button_style, color);
    }
    auto* const object = created.get() != nullptr ? &engine::reference_counted_part(*created.get()) : nullptr;
    window->replace_view(view_name, &object, false, false, true);
}
}
