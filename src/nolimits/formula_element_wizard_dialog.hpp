#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "nolimits/formula_element_question.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::gui {
struct DataExchange;
struct GUIObject;
}

namespace nolimits {
struct FormulaElementWizardDialog : engine::gui::Dialog {
    FormulaElementWizardDialog(std::string const* dialog_title, engine::Bitmap* preview, std::vector<FormulaElementQuestion>* asked);

    bool handle_pressed(engine::gui::GUIObject* source) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    std::vector<FormulaElementQuestion>* questions;
    std::string title;
    double value;
    double minimum;
    double maximum;
    std::int32_t integer_value;
    std::int32_t integer_minimum;
    std::int32_t integer_maximum;
    std::int32_t current_step;

    bool show_step(std::int32_t step);
    void set_description_lines(char const* text);
};

}
