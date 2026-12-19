#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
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
struct FormulaElementSetupDialog : engine::gui::Dialog {
    FormulaElementSetupDialog();
    ~FormulaElementSetupDialog() override;

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    std::string name;
    engine::IntrusivePointer<engine::Bitmap> preview;
    std::vector<FormulaElementQuestion> variables;
    std::vector<FormulaElementQuestion> questions;
    std::int32_t selected_question;

    void store_selected_question();
    void refresh_lists();
    void choose_preview();
    void add_question();
    void remove_question();
    void move_question_up();
    void move_question_down();
};

}
