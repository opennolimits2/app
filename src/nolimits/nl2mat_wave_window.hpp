#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/shader_program.hpp"
#include "nolimits/enum_choices.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct NL2MATWaveWindow : engine::gui::Dialog {
    NL2MATWaveWindow();

    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    engine::WaveFunction wave_function;
    std::array<float, 4> parameters;
    bool hides_units = false;
    std::int32_t wave_function_index;
    EnumChoices<engine::WaveFunction> wave_function_choices;
};
}
