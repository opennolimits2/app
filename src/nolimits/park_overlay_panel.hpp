#pragma once

#include "engine/gui/gui_dialog.hpp"
#include "nolimits/park_overlay.hpp"
#include "nolimits/settings.hpp"

#include <array>

namespace engine::gui {
struct DataExchange;
struct GUIObject;
struct ObjectEventData;
}

namespace nolimits {
struct ParkOverlayPanel : engine::gui::Dialog {
    ParkOverlayPanel();

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    std::array<ParkOverlay, 5> overlays;
    EditorViewType selected_type = EditorViewType::top;
    bool updating = false;

    ParkOverlay& selected_overlay();
    void apply_to_park();
    void update_transparency_label(float fraction);
    bool browse_image();
    void clear_overlay();
    void load_preset();
    void save_preset();
};
}
