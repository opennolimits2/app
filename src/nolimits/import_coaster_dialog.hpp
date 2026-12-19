#pragma once

#include "engine/gui/gui_dialog.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace engine::gui {
struct DataExchange;
}

namespace nolimits {
struct ImportCoasterEntry {
    std::string name;
    std::int32_t index = -1;
};

struct ImportCoasterDialog : engine::gui::Dialog {
    ImportCoasterDialog();
    ~ImportCoasterDialog() override;

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    std::vector<ImportCoasterEntry> entries;
    std::int32_t selected_index = -1;
};

}
