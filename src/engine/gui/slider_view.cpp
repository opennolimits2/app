#include "engine/gui/slider_view.hpp"

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/renderer.hpp"

#include <cmath>
#include <cstdint>

namespace engine::gui {
char const* SliderView::SliderKnob::skin_class_name() const {
    return !vertical ? "sliderKnob" : "verticalSliderKnob";
}

namespace {
constexpr auto HALF_PI = 1.5707964f;

double clamped_in_float(float value, double first, double second) {
    auto const lower = static_cast<float>(first < second ? first : second);
    auto const upper = static_cast<float>(second < first ? first : second);
    auto const below_upper = value < upper ? value : upper;
    return static_cast<double>(value > lower ? below_upper : lower);
}

std::int32_t knob_margin() {
    auto const scale_value = scale();
    return static_cast<std::int32_t>(scale_value + scale_value);
}

IntrusivePointer<SliderView::SliderKnob> constructed_slider_knob() {
    IntrusivePointer<SliderView::SliderKnob> created(new SliderView::SliderKnob());
    created->apply_current_skin();
    return created;
}
}

SliderView::SliderView() {
    knob = constructed_slider_knob();
    add_element(knob.get());
    flags |= static_cast<std::uint32_t>(ViewFlag::focusable);
    apply_current_skin();
}

SliderView::~SliderView() = default;

IntrusivePointer<View> SliderView::clone() {
    auto* copy = new SliderView();
    IntrusivePointer<View> owned_copy{copy};
    copy_properties(copy);
    copy->set_vertical(vertical);
    copy->set_integer_values(integer_values);
    copy->set_range(minimum, maximum);
    return owned_copy;
}

void SliderView::set_vertical(bool new_vertical) {
    if (vertical == new_vertical) {
        return;
    }
    vertical = new_vertical;
    knob->vertical = new_vertical;
    apply_current_skin();
    update_knob();
    invalidate_area(nullptr);
}

void SliderView::set_integer_values(bool new_integer_values) {
    if (integer_values == new_integer_values) {
        return;
    }
    integer_values = new_integer_values;
    if (new_integer_values) {
        this->set_integer_value(static_cast<std::int32_t>(this->numeric_value()));
        return;
    }
    this->set_numeric_value(static_cast<double>(integer_value()));
}

void SliderView::set_range(double new_minimum, double new_maximum) {
    if (minimum == new_minimum && maximum == new_maximum) {
        return;
    }
    minimum = new_minimum;
    maximum = new_maximum;
    update_knob();
    invalidate_area(nullptr);
}

bool SliderView::accepts_focus() {
    return is_enabled();
}

bool SliderView::update_knob() {
    auto const width = rect.width;
    auto const height = rect.height;
    auto const current = integer_values ? static_cast<double>(integer_value()) : this->numeric_value();
    auto fraction = 0.0;
    if (std::fabs(maximum - minimum) >= 0x1p-22) {
        auto const lower = maximum < minimum ? maximum : minimum;
        auto const upper = minimum < maximum ? maximum : minimum;
        auto const below_upper = current < upper ? current : upper;
        auto const clamped = current > lower ? below_upper : lower;
        fraction = (clamped - minimum) / (maximum - minimum);
    }
    auto& area = knob->rect;
    auto changed = false;
    if (knob_size.width != area.width) {
        area.width = knob_size.width;
        changed = true;
    }
    if (knob_size.height != area.height) {
        area.height = knob_size.height;
        changed = true;
    }
    auto const margin = knob_margin();
    std::int32_t x = 0;
    std::int32_t y = 0;
    if (!vertical) {
        auto const track = width - (area.width + margin * 2);
        x = round_to_integer(fraction * static_cast<double>(track)) + margin;
        y = (height - area.height) / 2;
    } else {
        x = (width - area.width) / 2;
        auto const track = height - (area.height + margin * 2);
        y = round_to_integer((1.0 - fraction) * static_cast<double>(track)) + margin;
    }
    if (x != area.x) {
        area.x = x;
        changed = true;
    }
    if (y != area.y) {
        area.y = y;
        changed = true;
    }
    return changed;
}

void SliderView::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    View::apply_skin_style(skin, skin_class, style);
    knob->as_gui_object()->set_skin_style_name(skin_style_name);
    style->find_size("knobSize", &knob_size, true);
}

void SliderView::size_changed(Size const* size) {
    update_knob();
    View::size_changed(size);
    invalidate_area(nullptr);
}

bool SliderView::mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const*) {
    auto const was_dragging = dragging;
    dragging = false;
    auto handled = false;
    if (!is_enabled()) {
        if (down) {
            explain_disabled();
        }
    } else if (button == MouseButton::left && down) {
        set_focused(true);
        auto const width = rect.width;
        auto const height = rect.height;
        auto const& area = knob->rect;
        auto const x = point->x;
        auto const y = point->y;
        handled = true;
        if (area.x <= x && area.y <= y && area.width + area.x > x && area.height + area.y > y) {
            if (!was_dragging) {
                fire_simple_event(ViewEvent::drag_started, 0);
            }
            dragging = true;
            auto const& dragged = knob->rect;
            drag_offset = vertical ? point->y - dragged.y : point->x - dragged.x;
        } else if (vertical) {
            if (y >= area.y + area.height && y < height && x >= 0 && x < width) {
                step(-0.1);
            } else if (y >= 0 && y < area.y && x >= 0 && x < width) {
                step(0.1);
            }
        } else if (x >= 0 && x < area.x && y >= 0 && y < height) {
            step(-0.1);
        } else if (x >= area.x + area.width && x < width && y >= 0 && y < height) {
            step(0.1);
        }
    }
    if (was_dragging && !dragging) {
        fire_simple_event(ViewEvent::drag_ended, 0);
    }
    return handled;
}

void SliderView::step(double fraction) {
    if (fraction == 0.0) {
        return;
    }
    auto const lower = minimum;
    if (integer_values) {
        auto const direction = fraction > 0.0 ? 1 : -1;
        auto const current = integer_value();
        auto const stepped = lower > maximum ? current - direction : current + direction;
        this->set_integer_value(static_cast<std::int32_t>(clamped_in_float(static_cast<float>(stepped), minimum, maximum)));
        return;
    }
    auto const delta = (maximum - lower) * fraction;
    auto const target = static_cast<float>(delta + this->numeric_value());
    this->set_numeric_value(clamped_in_float(target, minimum, maximum));
}

bool SliderView::mouse_moved(Point const* point) {
    View::mouse_moved(point);
    if (!dragging) {
        return true;
    }
    auto const width = rect.width;
    auto const height = rect.height;
    auto const margin = knob_margin();
    auto const& area = knob->rect;
    std::int32_t track = 0;
    std::int32_t position = 0;
    if (vertical) {
        track = height - area.height - margin * 2;
        position = track - point->y + drag_offset;
    } else {
        track = width - area.width - margin * 2;
        position = point->x - drag_offset;
    }
    auto target = minimum;
    if (position >= 1 && track > 0) {
        if (position >= track) {
            target = maximum;
        } else {
            auto const fraction = static_cast<double>(position) / static_cast<double>(track);
            target = fraction * (maximum - minimum) + minimum;
        }
    }
    if (integer_values) {
        auto const rounded = static_cast<float>(round_to_integer(target));
        this->set_integer_value(static_cast<std::int32_t>(clamped_in_float(rounded, minimum, maximum)));
        return true;
    }
    this->set_numeric_value(clamped_in_float(static_cast<float>(target), minimum, maximum));
    return true;
}

void SliderView::set_numeric_value(double new_value) {
    if (this->numeric_value() == new_value) {
        return;
    }
    View::set_numeric_value(new_value);
    if (integer_values) {
        return;
    }
    if (update_knob()) {
        invalidate_area(nullptr);
    }
}

void SliderView::set_integer_value(std::int32_t new_value) {
    if (integer_value() == new_value) {
        return;
    }
    View::set_integer_value(new_value);
    if (!integer_values) {
        return;
    }
    if (update_knob()) {
        invalidate_area(nullptr);
    }
}

bool SliderView::key_down(KeyCode key, std::int32_t, KeyAction action) {
    if (!has_focus()) {
        return false;
    }
    if (!is_enabled()) {
        return false;
    }
    auto const fine = is_key_pressed(KeyCode::shift);
    if (key == KeyCode::down || key == KeyCode::left) {
        if (action != KeyAction::released) {
            step(fine ? -0.01f : -0.1f);
        }
        return true;
    }
    if (key == KeyCode::right || key == KeyCode::up) {
        if (action != KeyAction::released) {
            step(fine ? 0.01f : 0.1f);
        }
        return true;
    }
    return false;
}

bool SliderView::navigate(NavigationEvent const* event) {
    if (!has_focus()) {
        return false;
    }
    if (!is_enabled()) {
        return false;
    }
    switch (event->command) {
    case NavigationCommand::select:
        return true;
    case NavigationCommand::up:
        if (!vertical) {
            return false;
        }
        if (event->pressed != NavigationPressState::released) {
            step(!integer_values ? static_cast<double>(0.1f) : 1.0);
        }
        return true;
    case NavigationCommand::down:
        if (!vertical) {
            return false;
        }
        if (event->pressed != NavigationPressState::released) {
            step(!integer_values ? static_cast<double>(-0.1f) : -1.0);
        }
        return true;
    case NavigationCommand::stick: {
        if (integer_values || !event->stick_active) {
            return false;
        }
        auto const angle = event->angle;
        auto amount = event->magnitude * event->magnitude * 0.05f;
        auto const reversed = vertical ? angle < -HALF_PI || angle > HALF_PI : angle < 0.0f;
        if (reversed) {
            amount = -amount;
        }
        step(static_cast<double>(amount));
        return true;
    }
    case NavigationCommand::stick_step: {
        if (!integer_values || event->pressed == NavigationPressState::released || !event->stick_active) {
            return false;
        }
        auto const angle = event->angle;
        auto const reversed = vertical ? angle > HALF_PI || angle < -HALF_PI : angle < 0.0f;
        step(reversed ? -1.0 : 1.0);
        return true;
    }
    default:
        return false;
    }
}

char const* SliderView::skin_class_name() const {
    return !vertical ? "slider" : "verticalSlider";
}

SliderView* SliderView::as_slider_view() {
    return this;
}
}
