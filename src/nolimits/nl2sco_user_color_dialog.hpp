#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "nolimits/scene_object_user_color.hpp"

namespace nolimits {
struct NL2SCOUserColorDialog : engine::gui::Dialog {
    NL2SCOUserColorDialog();

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    SceneObjectUserColor color;
    bool enabled = false;

    void update_enabled_controls();
};
}
