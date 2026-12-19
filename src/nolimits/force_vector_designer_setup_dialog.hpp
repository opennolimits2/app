#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "nolimits/settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::gui {
struct ComboBoxView;
}

namespace nolimits {
struct ForceVectorDesignerSetupDialog : engine::gui::Dialog {
    ForceVectorDesignerSetupDialog();

    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    FvdSettings settings;
    std::int32_t vertical_spline_selection;
    std::int32_t horizontal_spline_selection;
    std::int32_t roll_spline_selection;

private:
    static void fill_spline_combo(engine::gui::ComboBoxView* combo);
};
}
