#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstddef>
#include <string>

namespace engine::gui {
struct DataExchange;
struct GUIObject;
}

namespace nolimits {
struct SaveNoLimits2ElementDialog : engine::gui::Dialog {
    SaveNoLimits2ElementDialog();
    ~SaveNoLimits2ElementDialog() override;

    bool handle_pressed(engine::gui::GUIObject* source) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    std::string description;
    engine::IntrusivePointer<engine::Bitmap> preview;

    void choose_preview();
};

}
