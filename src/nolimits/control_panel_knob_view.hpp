#pragma once

#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/image_map_view.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
struct JobState;
}

namespace nolimits {
struct ControlPanelKnobView : engine::gui::ImageMapView {
    ControlPanelKnobView();

    bool mouse_cursor(engine::gui::Point const* point, engine::IntrusivePointer<engine::gui::SystemCursor>* cursor) override;
    bool accepts_focus() override;
    void paint(engine::gui::Graphics* graphics) override;
    bool mouse_moved(engine::gui::Point const* point) override;
    bool mouse_button(engine::MouseButton button, bool down, engine::gui::Point const* point, engine::KeyModifier const* modifiers) override;
    bool key_down(engine::KeyCode key, std::int32_t scan_code, engine::KeyAction action) override;
    bool navigate(engine::gui::NavigationEvent const* event) override;

    std::int32_t minimum_position = 0;
    std::int32_t maximum_position = 0;
    float minimum_angle = 0.0f;
    float maximum_angle = 0.0f;
    float pivot_x_fraction = 0.0f;
    float pivot_y_fraction = 0.0f;
    bool dragging = false;

    double value_for_position(std::int32_t position, double minimum, double maximum) const;
    std::int32_t position_for_value(double value, double minimum, double maximum) const;
    std::int32_t rounded_position(float fraction) const;
    float point_fraction(engine::gui::Point const* point) const;

private:
    static void replace_cursor(engine::IntrusivePointer<engine::gui::SystemCursor>* cursor, engine::gui::SystemCursorType type);
    static float angle_fraction(float angle_range, float angle_origin, float angle);
};

}
