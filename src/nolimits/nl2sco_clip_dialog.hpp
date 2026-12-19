#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "nolimits/scene_object_clip.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct NL2SCOClipDialog : engine::gui::Dialog {
    NL2SCOClipDialog(engine::FilePath const* new_base_path, engine::FilePath const* new_model_path);

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;

    SceneObjectClip clip;
    engine::FilePath const* base_path;
    engine::FilePath const* model_path;
    bool model_exists;

    void browse();
};

}
