#include "engine/gui/color_field_view.hpp"

#include "engine/color.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_color_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/ral_color_table.hpp"
#include "engine/job_state.hpp"

#include <cstdint>
#include <string>

namespace engine::gui {
bool ColorFieldView::handle_object_event(ObjectEventData const* data) {
    if (data->type != static_cast<std::uint8_t>(ViewEvent::pressed)) {
        return false;
    }
    if (!picks_color) {
        return false;
    }
    auto color = foreground_color;
    if (ColorDialog::choose_color(&color)) {
        set_foreground_color(color);
    }
    return true;
}

bool ColorFieldView::mouse_button(MouseButton button, bool down, Point const*, KeyModifier const*) {
    if (button != MouseButton::left || !down) {
        return false;
    }
    return press(false);
}

bool ColorFieldView::mouse_double_click(MouseButton button, Point const* point) {
    return fire_double_click(button, point);
}

IntrusivePointer<View> ColorFieldView::clone() {
    auto created = create_color_field_view();
    auto* field = created.release_ownership();
    IntrusivePointer<View> result{field};
    copy_properties(field);
    field->picks_color = picks_color;
    field->set_shows_tooltip_from_color(shows_tooltip_from_color);
    return result;
}

void ColorFieldView::set_foreground_color(std::uint32_t color) {
    auto const previous = foreground_color;
    View::set_foreground_color(color);
    if (previous != color && shows_tooltip_from_color) {
        update_tooltip_from_color();
    }
}

void ColorFieldView::set_shows_tooltip_from_color(bool shows) {
    if (shows_tooltip_from_color == shows) {
        return;
    }
    shows_tooltip_from_color = shows;
    if (shows) {
        update_tooltip_from_color();
    }
}

void ColorFieldView::update_tooltip_from_color() {
    JobState job;
    auto const* const table = RalColorTable::instance(job);
    auto const* const ral_color = table == nullptr ? nullptr : table->find_by_color(foreground_color);
    if (ral_color != nullptr) {
        set_tooltip("RAL " + std::to_string(ral_color->code) + " (" + ral_color->name + ")");
        return;
    }
    PackedColor const color{.channels = foreground_color};
    set_tooltip(std::to_string(color.red()) + " " + std::to_string(color.green()) + " " + std::to_string(color.blue()) + " (#" +
                color.hex_text(false, false) + ")");
}

ColorFieldView::ColorFieldView() {
    foreground_color = 0xff000000;
    apply_current_skin();
}

char const* ColorFieldView::skin_class_name() const {
    return "colorfieldView";
}

ColorFieldView* ColorFieldView::as_color_field_view() {
    return this;
}
}
