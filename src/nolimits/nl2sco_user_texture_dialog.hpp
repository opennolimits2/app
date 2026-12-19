#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "nolimits/scene_object_data.hpp"

namespace nolimits {
struct NL2SCOUserTextureDialog : engine::gui::Dialog {
    explicit NL2SCOUserTextureDialog(engine::FilePath const* new_base_path);

    bool handle_pressed(engine::gui::GUIObject* source) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;

    SceneObjectUserTextureSlot slot;
    engine::FilePath base_path;

    void browse();
};
}
