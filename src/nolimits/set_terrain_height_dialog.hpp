#pragma once

#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"

#include <array>
#include <cstddef>

namespace engine::gui {
struct DataExchange;
struct GUIObject;
}

namespace nolimits {
struct SetTerrainHeightDialog : engine::gui::Dialog {
    SetTerrainHeightDialog();

    bool handle_pressed(engine::gui::GUIObject* source) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;

    float height = 1.0f;
};

}
