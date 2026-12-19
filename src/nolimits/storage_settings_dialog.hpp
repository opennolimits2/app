#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
enum class TransportType;

struct StorageSettingsDialog : engine::gui::Dialog {
    StorageSettingsDialog();

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    std::string first_transport_text;
    std::string second_transport_text;
    std::string name;
    std::vector<std::string> other_section_names;
    bool transport_enabled;
    TransportType transport_type;
    std::uint8_t building;
    std::uint32_t roof_color;
    std::uint32_t side_color;
    std::uint32_t frame_color;
};

}
