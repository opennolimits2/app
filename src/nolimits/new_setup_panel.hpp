#pragma once

#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/intrusive_pointer.hpp"

namespace nolimits {
struct NewSetupPanel : engine::gui::Dialog {
    NewSetupPanel();

    static engine::IntrusivePointer<NewSetupPanel>& instance_owner();
    static NewSetupPanel* instance();
    static void release_instance();

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    void refresh_volumes();

    bool updating_controls = false;
};
}
