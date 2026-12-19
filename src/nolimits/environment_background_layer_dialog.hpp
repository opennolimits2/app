#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "nolimits/background.hpp"
#include "nolimits/environment_background_layer.hpp"

#include <span>
#include <string>

namespace nolimits {
struct EnvironmentBackgroundLayerDialog : engine::gui::Dialog {
    EnvironmentBackgroundLayerDialog(char const* category_text, engine::FilePath const& base_path);

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;

    EnvironmentBackgroundLayer layer;
    std::string category;
    engine::FilePath base;

    void browse_texture(char const* name);

private:
    bool percentage_label(engine::gui::ObjectEventData const* data, char const* label);
};
}
