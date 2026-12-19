#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "nolimits/setup_dialog.hpp"
#include "nolimits/wooden_support_options.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct WoodenSupportsGeneratorDialog : engine::gui::Dialog {
    WoodenSupportsGeneratorDialog();

    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    WoodenSupportOptions options;
    std::int32_t build_mode_choice = 0;
    std::int32_t build_style_choice = 0;
    std::int32_t bent_spacing_choice = 0;
    SetupOptionList build_style_options;
};

}
