#include "engine/intrusive_pointer.hpp"
#include "nolimits/control_panel13_state_switch_view.hpp"
#include "nolimits/control_panel3_state_switch_view.hpp"
#include "nolimits/control_panel7_state_switch_view.hpp"
#include "nolimits/control_panel_knob_view.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/gui/gui.hpp"
#include "nolimits/control_panel_view.hpp"
#include "nolimits/main_intern.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace nolimits {

namespace {

constexpr std::size_t KNOB_IMAGE_COUNT = 13;

constexpr float MINIMUM_ANGLE_RANGE = 0x1p-22f;


void load_knob_image(engine::gui::ImageMapView& view, engine::JobState* job, char const* path_text, std::int32_t value) {
    engine::FilePath const path(path_text);
    view.load_image(*job, path, value);
}

}

void ControlPanelKnobView::replace_cursor(engine::IntrusivePointer<engine::gui::SystemCursor>* cursor, engine::gui::SystemCursorType type) {
    cursor->reset(engine::gui::SystemCursor::for_type(type).release_ownership());
}

float ControlPanelKnobView::angle_fraction(float angle_range, float angle_origin, float angle) {
    if (!(angle_range >= MINIMUM_ANGLE_RANGE)) {
        return 0.0f;
    }
    auto const fraction = (angle - angle_origin) / angle_range;
    auto const limited = std::fmin(fraction, 1.0f);
    return fraction > 0.0f ? limited : 0.0f;
}

std::int32_t ControlPanelKnobView::rounded_position(float fraction) const {
    auto const maximum = maximum_position;
    auto const minimum = minimum_position;
    auto const scaled = fraction * static_cast<float>(maximum - minimum) + static_cast<float>(minimum);
    auto const rounding = !(scaled >= 0.0f) ? -0.49999988f : 0.5f;
    auto const rounded = static_cast<std::int32_t>(scaled + rounding);
    auto const limited = rounded < maximum ? rounded : maximum;
    return minimum < rounded ? limited : minimum;
}

float ControlPanelKnobView::point_fraction(engine::gui::Point const* point) const {
    auto const angle_origin = minimum_angle;
    auto const angle_range = maximum_angle - angle_origin;
    if (!(angle_range >= MINIMUM_ANGLE_RANGE)) {
        return 0.0f;
    }
    auto const view_width = static_cast<float>(rect.width);
    auto const view_height = static_cast<float>(rect.height);
    auto const horizontal_offset = pivot_x_fraction * view_width;
    auto const horizontal = static_cast<float>(point->x) - horizontal_offset;
    auto const vertical_offset = pivot_y_fraction * view_height;
    auto const vertical = static_cast<float>(point->y) - vertical_offset;
    auto const angle = std::atan2(horizontal, -vertical);
    return angle_fraction(angle_range, angle_origin, angle);
}

ControlPanelKnobView::ControlPanelKnobView() {
    set_fix_alpha(true);
    flags = flags & ~static_cast<std::uint32_t>(engine::gui::ViewFlag::focusable);
}

ControlPanel13StateSwitchView::ControlPanel13StateSwitchView(engine::JobState* job, engine::RefObject* event_callback, std::string const& identifier,
                                                                 engine::gui::BitmapLoader* bitmap_loader) {
    set_event_callback_object(event_callback);
    set_bitmap_loader(bitmap_loader);
    set_identifier_string(identifier);
    minimum_position = 0;
    maximum_position = 12;
    minimum_angle = -2.3561945f;
    maximum_angle = 2.3561945f;
    pivot_x_fraction = 0.4453125f;
    pivot_y_fraction = 0.3828125f;
    reserve_images(KNOB_IMAGE_COUNT);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_225deg.png", 0);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_247_5deg.png", 1);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_270deg.png", 2);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_292_5deg.png", 3);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_315deg.png", 4);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_337_5deg.png", 5);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_0deg.png", 6);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_22_5deg.png", 7);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_45deg.png", 8);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_67_5deg.png", 9);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_90deg.png", 10);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_112_5deg.png", 11);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_135deg.png", 12);
}

ControlPanel3StateSwitchView::ControlPanel3StateSwitchView(engine::JobState* job, engine::RefObject* event_callback, std::string const& identifier,
                                                               engine::gui::BitmapLoader* bitmap_loader) {
    set_event_callback_object(event_callback);
    set_bitmap_loader(bitmap_loader);
    set_identifier_string(identifier);
    minimum_position = -1;
    maximum_position = 1;
    minimum_angle = -1.9634954f;
    maximum_angle = 1.9634954f;
    pivot_x_fraction = 0.4453125f;
    pivot_y_fraction = 0.3828125f;
    reserve_images(3);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_247_5deg.png", -1);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_0deg.png", 0);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_112_5deg.png", 1);
}

ControlPanel7StateSwitchView::ControlPanel7StateSwitchView(engine::JobState* job, engine::RefObject* event_callback, std::string const& identifier,
                                                               engine::gui::BitmapLoader* bitmap_loader) {
    set_event_callback_object(event_callback);
    set_bitmap_loader(bitmap_loader);
    set_identifier_string(identifier);
    minimum_position = -3;
    maximum_position = 3;
    minimum_angle = -2.3561945f;
    maximum_angle = 2.3561945f;
    pivot_x_fraction = 0.4453125f;
    pivot_y_fraction = 0.3828125f;
    reserve_images(7);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_225deg.png", -3);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_270deg.png", -2);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_315deg.png", -1);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_0deg.png", 0);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_45deg.png", 1);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_90deg.png", 2);
    load_knob_image(*this, job, "base:data/coaster/controlpanel/rendered/switch1_135deg.png", 3);
}

double ControlPanelKnobView::value_for_position(std::int32_t position, double minimum, double maximum) const {
    auto const range = maximum_position - minimum_position;
    if (range == 0) {
        return minimum;
    }
    auto const fraction = static_cast<double>(position - minimum_position) / static_cast<double>(range);
    return fraction * (maximum - minimum) + minimum;
}

std::int32_t ControlPanelKnobView::position_for_value(double value, double minimum, double maximum) const {
    if (!(std::fabs(maximum - minimum) >= 0x1p-22)) {
        return minimum_position;
    }
    auto const fraction = (value - minimum) / (maximum - minimum);
    auto scaled = fraction * static_cast<double>(maximum_position - minimum_position);
    scaled = scaled + static_cast<double>(minimum_position);
    auto const rounding = scaled < 0.0 ? -0x1.ffffffffffffcp-2 : 0.5;
    auto const position = static_cast<std::int32_t>(scaled + rounding);
    auto const limited = position < maximum_position ? position : maximum_position;
    return minimum_position < position ? limited : minimum_position;
}

bool ControlPanelKnobView::accepts_focus() {
    return is_enabled();
}

bool ControlPanelKnobView::key_down(engine::KeyCode key, std::int32_t, engine::KeyAction action) {
    auto* gui_object = this;
    auto const decreases = key == engine::KeyCode::down || key == engine::KeyCode::left;
    if (!decreases && key != engine::KeyCode::right && key != engine::KeyCode::up) {
        return false;
    }
    if (action == engine::KeyAction::released) {
        return true;
    }
    auto const current = gui_object->integer_value();
    std::int32_t position = 0;
    if (decreases) {
        auto const lowered = static_cast<std::int32_t>(static_cast<std::uint32_t>(current) - 1u);
        auto const limited = lowered < maximum_position ? lowered : maximum_position;
        position = lowered > minimum_position ? limited : minimum_position;
    } else {
        auto const raised = static_cast<std::int32_t>(static_cast<std::uint32_t>(current) + 1u);
        auto const limited = raised >= maximum_position ? maximum_position : raised;
        position = current < minimum_position ? minimum_position : limited;
    }
    gui_object->set_integer_value(position);
    return true;
}

bool ControlPanelKnobView::mouse_cursor(engine::gui::Point const* point, engine::IntrusivePointer<engine::gui::SystemCursor>* cursor) {
    auto* const gui_object = this;
    if (!gui_object->is_enabled()) {
        return false;
    }
    if (dragging) {
        replace_cursor(cursor, engine::gui::SystemCursorType::closed_hand);
        return true;
    }
    std::uint32_t color = 0;
    if (!pixel_at(point, &color)) {
        return false;
    }
    if (static_cast<std::int32_t>(color) >= 0) {
        return false;
    }
    replace_cursor(cursor, engine::gui::SystemCursorType::pointing_hand);
    return true;
}

bool ControlPanelKnobView::mouse_moved(engine::gui::Point const* point) {
    auto* const gui_object = this;
    if (!gui_object->is_enabled()) {
        return false;
    }
    if (dragging) {
        gui_object->set_integer_value(rounded_position(point_fraction(point)));
        return true;
    }
    std::uint32_t color = 0;
    auto const hit = pixel_at(point, &color);
    return hit && static_cast<std::int32_t>(color) < 0;
}

bool ControlPanelKnobView::mouse_button(engine::MouseButton button, bool down, engine::gui::Point const* point, engine::KeyModifier const*) {
    auto* const gui_object = this;
    auto const handled = button == engine::MouseButton::left && gui_object->is_enabled();
    if (!handled) {
        return false;
    }
    dragging = down;
    if (down) {
        gui_object->set_integer_value(rounded_position(point_fraction(point)));
    }
    return true;
}

bool ControlPanelKnobView::navigate(engine::gui::NavigationEvent const* event) {
    auto* const gui_object = this;
    using engine::gui::NavigationCommand;
    if (event->command == NavigationCommand::stick) {
        if (!event->stick_active) {
            return false;
        }
        auto const angle_origin = minimum_angle;
        auto const angle_range = maximum_angle - angle_origin;
        auto const fraction = angle_fraction(angle_range, angle_origin, event->angle);
        gui_object->set_integer_value(rounded_position(fraction));
        return true;
    }
    if (event->command == NavigationCommand::down) {
        if (event->pressed == engine::gui::NavigationPressState::released) {
            return true;
        }
        auto const current = gui_object->integer_value();
        auto const lowered = static_cast<std::int32_t>(static_cast<std::uint32_t>(current) - 1u);
        auto const limited = lowered < maximum_position ? lowered : maximum_position;
        gui_object->set_integer_value(lowered > minimum_position ? limited : minimum_position);
        return true;
    }
    if (event->command == NavigationCommand::up) {
        if (event->pressed == engine::gui::NavigationPressState::released) {
            return true;
        }
        auto const current = gui_object->integer_value();
        auto const raised = static_cast<std::int32_t>(static_cast<std::uint32_t>(current) + 1u);
        auto const limited = raised >= maximum_position ? maximum_position : raised;
        gui_object->set_integer_value(current < minimum_position ? minimum_position : limited);
        return true;
    }
    return false;
}

void ControlPanelKnobView::paint(engine::gui::Graphics* graphics) {
    paint_focus_frame(*this, graphics);
}

}
