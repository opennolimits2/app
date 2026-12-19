#include "nolimits/editor_base_new_dialog.hpp"

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_default_paths.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/string_tools.hpp"
#include "engine/text_format.hpp"
#include "nolimits/editor_commands.hpp"
#include "nolimits/editor_new_dialog.hpp"
#include "nolimits/extract_package_dialog.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_creation.hpp"
#include "nolimits/setup_dialog.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
namespace {
bool is_allowed_name_character(std::uint32_t character) {
    switch (character) {
    case ' ':
    case '(':
    case ')':
    case '-':
    case '_':
        return true;
    default:
        return ('0' <= character && character <= '9') || ('a' <= character && character <= 'z') || ('A' <= character && character <= 'Z');
    }
}

void validate_park_name(engine::gui::DataExchange* exchange, char const* identifier) {
    auto const view = engine::gui::find_view_to_validate(exchange, identifier);
    if (view.get() == nullptr) {
        return;
    }
    auto text = view->wide_string_value();
    engine::trim_wide(text);
    if (text.empty()) {
        exchange->report_validation(view.get(), false, "Name does not contain any characters");
        return;
    }
    for (auto const character : text) {
        if (!is_allowed_name_character(static_cast<std::uint32_t>(character))) {
            exchange->report_validation(view.get(), false, "Invalid character in name.\nAllowed characters are: _,-, ,(,),[0-9],[a-z],[A-Z]");
            return;
        }
    }
    exchange->report_validation(view.get(), true, "");
}
}

EditorBaseNewDialog::EditorBaseNewDialog(engine::FilePath const& layout_path) {
    load_path(layout_path, true);
}

void EditorBaseNewDialog::update_controls() {
    engine::gui::Dialog::update_controls();
    update_park_path_text();
    updating_controls = true;
}

void EditorBaseNewDialog::update_park_path_text() {
    std::string name_text;
    std::string path_text;
    engine::FilePath combined;
    auto* const window = this;
    if (!window->get_view_string("parkname", &name_text)) {
        return;
    }
    if (!window->get_view_string("parkpath", &path_text)) {
        return;
    }
    auto const was_updating = updating_controls;
    if (was_updating != 0) {
        updating_controls = false;
    }
    engine::trim(name_text);
    combined.set_text(path_text.c_str());
    if (name_appended) {
        combined.reduce_to_directory();
        name_appended = false;
    }
    if (!name_text.empty()) {
        combined.append_component(name_text.c_str());
        name_appended = true;
    }
    combined.get_text(path_text);
    window->set_view_string("parkpath", path_text.c_str());
    if (was_updating != 0) {
        updating_controls = true;
    }
}

void EditorBaseNewDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange->string("parkname", &park_name, true);
    exchange->path("parkpath", &park_path);
    validate_park_name(exchange, "parkname");
    exchange->validate_path_effect("parkpath", false, false, true);
}

bool EditorBaseNewDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::string_value_changed)) {
        return false;
    }
    if (!updating_controls) {
        return false;
    }
    if (source->has_identifier("parkname")) {
        update_park_path_text();
        return true;
    }
    if (!source->has_identifier("parkpath")) {
        return false;
    }
    name_appended = false;
    return true;
}

bool EditorBaseNewDialog::handle_pressed(engine::gui::GUIObject* source) {
    auto* const window = this;
    if (source->has_identifier("browsepathbutton")) {
        engine::FilePath current;
        std::string path_text;
        if (window->get_view_string("parkpath", &path_text)) {
            current.set_text(path_text.c_str());
        } else {
            current.assign(park_path);
        }
        if (name_appended) {
            current.reduce_to_directory();
        }
        engine::gui::GuiDefaultPaths::instance().remember_default_path("nolimits::browseparks", current);
        engine::FilePath chosen;
        {
            engine::FilePath initial;
            auto const accepted = choose_folder_dialog("Select Park Path", "nolimits::browseparks", &initial, &chosen);
            if (!accepted) {
                return true;
            }
        }
        park_path.assign(chosen);
        transfer_data(false, "parkpath");
        name_appended = false;
        update_park_path_text();
        return true;
    }
    if (!source->has_identifier("gui.ok")) {
        return false;
    }
    if (!transfer_data(true, nullptr)) {
        return true;
    }
    if (engine::File::path_exists(park_path)) {
        auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::error_icon;
        engine::gui::MessageDialog::show_modal(title(), "The folder already exists. Please choose a non-existing folder.", &buttons);
        return true;
    }
    std::string question_text;
    auto const format = question();
    {
        std::string path_text;
        park_path.get_text(path_text);
        engine::format_text(question_text, format, path_text.c_str());
    }
    auto const buttons = engine::gui::MessageDialogFlag::yes_no | engine::gui::MessageDialogFlag::first_default;
    if (engine::gui::MessageDialog::show_modal(title(), question_text.c_str(), &buttons) == engine::gui::DialogResult::answered_yes) {
        request_close(engine::gui::DialogResult::accepted);
    }
    return true;
}

void EditorBaseNewDialog::park_file_path(engine::FilePath* path) const {
    std::string extension;
    path->assign(park_path);
    path->append_component(park_name.c_str());
    path->get_extension(extension);
    if (extension != ".nl2park") {
        path->append(".nl2park");
    }
}
}
