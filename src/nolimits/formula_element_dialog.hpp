#pragma once

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/formula_element.hpp"
#include "nolimits/formula_element_question.hpp"

#include <cstdint>
#include <vector>

namespace engine {
struct JobState;
}

namespace engine::gui {
struct DataExchange;
struct GUIObject;
}

namespace nolimits {

struct FormulaElementDialog : engine::gui::Dialog {
    FormulaElementDialog();
    ~FormulaElementDialog() override;

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    void help_requested() override;
    bool accepts_close_request(bool forced) override;
    void update(std::int32_t milliseconds) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    FormulaElement model;
    engine::FilePath file_path;
    std::int32_t last_edit_milliseconds = 0;
    bool modified = false;
    bool check_pending = false;
    bool checking_enabled = false;

    void check_formula(bool final_check);
    void open_file();
    void save();
    void save_as();
    void open_setup();
};

}
