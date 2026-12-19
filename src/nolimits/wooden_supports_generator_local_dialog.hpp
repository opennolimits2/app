#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "nolimits/section.hpp"
#include "nolimits/wooden_support_options.hpp"

namespace nolimits {
struct WoodenSupportsGeneratorLocalDialog : engine::gui::Dialog {
    WoodenSupportsGeneratorLocalDialog();

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    WoodenSupportFlag wooden_support_flags{};
    WoodenSupportOptions options;
    WoodenBentSpacing bent_spacing_choice = WoodenBentSpacing::nine_feet;
    WoodenBentSpacing bent_spacing_option = WoodenBentSpacing::nine_feet;

    void update_control_states();

private:
    static void exchange_flag(engine::gui::DataExchange* exchange, char const* name, WoodenSupportFlag& flags, WoodenSupportFlag flag);
};
}
