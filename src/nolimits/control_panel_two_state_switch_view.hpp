#pragma once

#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/image_map_view.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
struct ControlPanelTwoStateSwitchView : engine::gui::ImageMapView {
    ControlPanelTwoStateSwitchView(engine::JobState* job, engine::RefObject* event_callback, std::string const& identifier,
                                     engine::gui::BitmapLoader* bitmap_loader);

    void set_boolean_value(bool value) override;
    void set_integer_value(std::int32_t value) override;
    bool accepts_focus() override;
    void paint(engine::gui::Graphics* graphics) override;
    bool mouse_button(engine::MouseButton button, bool down, engine::gui::Point const* point, engine::KeyModifier const* modifiers) override;
    bool key_down(engine::KeyCode key, std::int32_t scan_code, engine::KeyAction action) override;
    bool navigate(engine::gui::NavigationEvent const* event) override;
};
}
