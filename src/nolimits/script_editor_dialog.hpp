#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "nolimits/script.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
struct NL2ScriptEditorDialog : engine::gui::Dialog {
    NL2ScriptEditorDialog(bool new_settings_only, char const* new_base_text, engine::FilePath const* new_base_path);

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    Script script;
    bool settings_only;
    bool private_vm = false;
    std::string base_text;
    engine::FilePath script_file_path;
    engine::FilePath base_path;

    void update_title();
    void update_controls(bool refreshes_resources);
    void apply_class_file(engine::FilePath const& file);
    void open_script_file();
    void close_editor();
    void create_script_file();
    void browse_preview();
    void browse_class();
    void browse_class_path();
    void add_resource();
    void remove_resource();

private:
    static bool has_local_base(engine::FilePath const& base);
    static bool validate_class_name(void* unused, engine::gui::View* view, std::string* message);
};

}
