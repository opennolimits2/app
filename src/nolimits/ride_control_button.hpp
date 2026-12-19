#pragma once

#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/control_panel_button_view.hpp"
#include "nolimits/control_panel_layout.hpp"
#include "nolimits/control_panel_view.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
struct RideControlButton {
    engine::IntrusivePointer<engine::gui::View> view;
    std::uint32_t press_flash_start = 0;
    std::uint32_t glow_flash_start = 0;
    std::uint32_t glow_flash_duration = 200;
    bool lit = false;
    bool glowing = false;
    bool press_flashing = false;
    bool glow_flashing = false;
    bool blinking = false;
    bool blink_lit = false;

    void update(std::uint32_t time);
    void set_lit(bool new_lit);
    void set_blinking(bool new_blinking);
    void enable(bool enabled, char const* reason);
    engine::IntrusivePointer<ControlPanelButtonView> create(engine::JobState* job, engine::RefObject* event_callback, std::string const& identifier,
                                                        engine::gui::BitmapLoader* bitmap_loader, ControlPanelButtonStyle button_style, ControlPanelColor color);
    void reset();
    void place(engine::JobState* job, engine::RefObject* event_callback, engine::gui::View* container, ControlPanelLayout const* layout, std::int32_t* cursor,
               std::size_t control_index, std::int32_t button_index, ControlPanelColor color, std::int32_t x, engine::gui::BitmapLoader* bitmap_loader);
    void apply_station_state(bool enabled, bool active);
    void apply_mode(bool enabled, std::string const& reason, bool active, bool gate);
    void flash_pressed();
    static void show_image(engine::gui::View* button_view, bool image_lit, bool image_glowing);
    void install(engine::gui::Window* window, engine::JobState* job, engine::RefObject* event_callback, engine::RefObject* bitmap_loader, std::size_t control_index,
                 std::int32_t button_index, ControlPanelButtonStyle button_style, ControlPanelColor color, char const* view_name);
};
}
