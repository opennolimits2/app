#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "nolimits/script_collection.hpp"
#include "nolimits/script_parameter_dialog.hpp"
#include "nolimits/script_parameter_option_list.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
struct NL2ScriptParameterDialog : engine::gui::Dialog {
    NL2ScriptParameterDialog(bool has_base, char const* new_base_text, engine::FilePath const* new_base_path);
    ~NL2ScriptParameterDialog() override;

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    ScriptParameter parameter;
    bool updating_controls = false;
    std::string base_text;
    engine::FilePath base_path;
    ScriptParameterOptionList types;
    ScriptParameterOptionList lights;

    void update_type_controls();
    void browse_resource();
    void fill_combo(char const* name, std::vector<ScriptParameterOption> const& options);
};
}
