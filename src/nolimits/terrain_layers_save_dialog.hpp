#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::gui {
struct DataExchange;
struct GUIObject;
}

namespace nolimits {
struct TerrainLayersSaveDialog : engine::gui::Dialog {
    explicit TerrainLayersSaveDialog(bool water_setup);
    ~TerrainLayersSaveDialog() override;

    bool handle_pressed(engine::gui::GUIObject* source) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;

    std::string description;
    engine::IntrusivePointer<engine::Bitmap> preview;
    bool saves_water_setup;

    void choose_preview();
};
}
