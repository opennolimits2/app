#include "nolimits/nl2mat_wave_window.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/main.hpp"

#include <cstdint>

namespace nolimits {
NL2MATWaveWindow::NL2MATWaveWindow() {
    using engine::WaveFunction;
    wave_function_choices.add_choice("Sine", WaveFunction::sine, true);
    wave_function_choices.add_choice("Cosine", WaveFunction::cosine, false);
    wave_function_choices.add_choice("Triangle", WaveFunction::triangle, false);
    wave_function_choices.add_choice("Square", WaveFunction::square, false);
    wave_function_choices.add_choice("Sawtooth", WaveFunction::sawtooth, false);
    wave_function_choices.add_choice("Inverse Sawtooth", WaveFunction::inverse_sawtooth, false);
    wave_function = WaveFunction::sine;
    wave_function_index = wave_function_choices.index_from_value(WaveFunction::sine);
    parameters = {0.0f, 0.0f, 0.0f, 0.0f};
    engine::FilePath const layout_path("base:data/gui/editor/scenery/nl2matwavewindow.xml");
    load_path(layout_path, true);
}

bool NL2MATWaveWindow::confirm_close(engine::gui::DialogResult reason) {
    auto const confirmed = Dialog::confirm_close(reason);
    if (reason == engine::gui::DialogResult::accepted && confirmed) {
        wave_function = wave_function_choices.value_at(wave_function_index);
    }
    return confirmed;
}

void NL2MATWaveWindow::update_controls() {
    auto* const window = this;
    wave_function_index = wave_function_choices.index_from_value(wave_function);
    auto combo = window->find_combo_box_view("func.combobox");
    if (combo.get() != nullptr) {
        combo->clear_items(false);
        for (auto const& choice : wave_function_choices.choices) {
            combo->add_item(choice.text.c_str(), false);
        }
        combo->refresh_items();
    }
    if (hides_units) {
        window->set_view_text("baseunit.label", "");
        window->set_view_text("ampunit.label", "");
    }
    Dialog::update_controls();
}

void NL2MATWaveWindow::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    exchange->integer("func.combobox", &wave_function_index);
    exchange->float_value("base.textfield", &parameters[0]);
    exchange->float_value("amp.textfield", &parameters[1]);
    exchange->float_value("phase.textfield", &parameters[2]);
    exchange->float_value("freq.textfield", &parameters[3]);
}
}
