#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct AddElementDialog : engine::gui::Dialog {
    AddElementDialog();

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    bool reverse_available = false;
    double scale = 1.0;
    bool mirror = false;
    bool reverse = false;
    bool full_orientation = false;
    bool updating_scale = false;

    void set_scale_controls(double value);
};

AddElementDialog* create_add_element_dialog();
}
