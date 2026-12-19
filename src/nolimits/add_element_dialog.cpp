#include "nolimits/add_element_dialog.hpp"

#include "engine/gui/slider_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/main.hpp"
#include "engine/file_path.hpp"

#include <cmath>
#include <cstdint>
#include <memory>
#include <new>

namespace nolimits {

namespace {

constexpr auto MINIMUM_SCALE_PERCENT = 25.0;
constexpr auto MAXIMUM_SCALE_PERCENT = 300.0;
constexpr auto PERCENT_FACTOR = 100.0;

struct ScaleUpdateReset {
    AddElementDialog& dialog;

    ~ScaleUpdateReset() {
        dialog.updating_scale = false;
    }
};

}

void AddElementDialog::update_controls() {
    auto& window = *this;
    auto slider = window.find_slider_view("scale.slider");
    if (slider.get() != nullptr) {
        slider->set_range(MINIMUM_SCALE_PERCENT, MAXIMUM_SCALE_PERCENT);
    }
    auto text_field = window.find_text_field_view("scale.textfield");
    if (text_field.get() != nullptr) {
        text_field->set_number_range(MINIMUM_SCALE_PERCENT, MAXIMUM_SCALE_PERCENT);
    }
    window.set_view_visible("reverse.checkbox", reverse_available);
    set_scale_controls(scale * PERCENT_FACTOR);
    Dialog::update_controls();
}

void AddElementDialog::set_scale_controls(double value) {
    auto& window = *this;
    auto text_field = window.find_text_field_view("scale.textfield");
    if (text_field.get() != nullptr) {
        text_field->set_numeric_value(value);
    }
    auto slider = window.find_slider_view("scale.slider");
    if (slider.get() != nullptr) {
        slider->set_numeric_value(value);
    }
}

bool AddElementDialog::confirm_close(engine::gui::DialogResult reason) {
    if (reason == engine::gui::DialogResult::accepted) {
        auto text_field = find_text_field_view("scale.textfield");
        if (text_field.get() != nullptr) {
            auto const value = text_field->numeric_value();
            auto const clamped = std::fmin(value, MAXIMUM_SCALE_PERCENT) / PERCENT_FACTOR;
            scale = !(value <= MINIMUM_SCALE_PERCENT) ? clamped : 0.25;
        }
    }
    return Dialog::confirm_close(reason);
}

void AddElementDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange->check_box("mirror.checkbox", &mirror);
    exchange->check_box("reverse.checkbox", &reverse);
    exchange->check_box("fullorientation.checkbox", &full_orientation);
}

bool AddElementDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (updating_scale || data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::numeric_value_changed)) {
        return false;
    }
    if (source->has_identifier("scale.slider")) {
        if (updating_scale) {
            return true;
        }
        updating_scale = true;
        ScaleUpdateReset const reset{*this};
        auto const value = engine::gui::object_event_number(data);
        auto const rounded = static_cast<std::int32_t>(value + (value < 0.0 ? -0x1.ffffffffffffcp-2 : 0.5));
        set_scale_controls(static_cast<double>(rounded));
        return true;
    }
    if (source->has_identifier("scale.textfield")) {
        if (updating_scale) {
            return true;
        }
        updating_scale = true;
        ScaleUpdateReset const reset{*this};
        set_scale_controls(engine::gui::object_event_number(data));
        return true;
    }
    return false;
}

AddElementDialog::AddElementDialog() {
    {
        engine::FilePath const path("base:data/gui/editor/element/addelementdialog.xml");
        load_path(path, true);
    }
    reverse_available = true;
}

AddElementDialog* create_add_element_dialog() {
    return new AddElementDialog();
}

}
