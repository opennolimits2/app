#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "nolimits/settings.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
struct VirtualRealityDialog : engine::gui::Dialog {
    VirtualRealityDialog();
    ~VirtualRealityDialog() override;

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    Settings settings;
};

void show_virtual_reality_settings();
}
