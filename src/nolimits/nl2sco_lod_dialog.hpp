#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "nolimits/scene_object_data.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
struct NL2SCOLodDialog : engine::gui::Dialog {
    explicit NL2SCOLodDialog(engine::FilePath const* new_base_path);

    bool handle_pressed(engine::gui::GUIObject* source) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;

    SceneObjectLod lod;
    engine::FilePath const* base_path;

    void browse();
};

}
