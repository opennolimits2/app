#include "nolimits/script_editor_dialog.hpp"

#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_string_edit_dialog.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/nlvm/class_name.hpp"
#include "engine/string_tools.hpp"
#include "engine/text_format.hpp"
#include "nolimits/chosen_files.hpp"
#include "nolimits/editor_track_panels.hpp"
#include "nolimits/main.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/script_browser.hpp"
#include "nolimits/setup_dialog.hpp"
#include "nolimits/texture_browser.hpp"
#include "nolimits/version.hpp"
#include "nolimits/various_types.hpp"
#include "engine/file_path.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace nolimits {

namespace {

constexpr auto RESOURCE_ID_BUTTONS = engine::gui::StringEditFlag::trims_text | engine::gui::StringEditFlag::requires_input;
constexpr std::int32_t RESOURCE_ID_MAXIMUM_LENGTH = 0x14;
constexpr std::int32_t NO_SELECTION = -1;
constexpr std::int32_t message_level = 10;
constexpr std::size_t LONG_TITLE_LIMIT = 0x38;

}

bool NL2ScriptEditorDialog::has_local_base(engine::FilePath const& base) {
    return base.text[0] == '/' || base.protocol_separator() == -1;
}

bool NL2ScriptEditorDialog::validate_class_name(void*, engine::gui::View* view, std::string* message) {
    auto const& value = view->string_value();
    auto const size = value.size();
    if (size != 0) {
        std::string token;
        auto valid = value[size - 1] != '.' && value[0] != '.';
        for (std::size_t index = 0; index != size; ++index) {
            auto const character = value[index];
            if (character != '.') {
                token.push_back(character);
                continue;
            }
            auto const identifier = engine::is_identifier(token.c_str());
            auto const unempty_valid = token.empty() ? false : valid;
            valid = identifier ? unempty_valid : false;
            token.clear();
        }
        auto final_valid = false;
        if (!token.empty()) {
            auto const identifier = engine::is_identifier(token.c_str());
            final_valid = identifier ? valid : false;
        }
        if (final_valid) {
            return true;
        }
    }
    message->assign("Not a valid Class name");
    return false;
}

NL2ScriptEditorDialog::NL2ScriptEditorDialog(bool new_settings_only, char const* new_base_text, engine::FilePath const* new_base_path)
    : settings_only(new_settings_only) {
    script.shared_vm = true;
    if (new_settings_only) {
        base_text.assign(new_base_text);
        base_path.assign(*new_base_path);
    } else {
        base_text.assign("Script Base");
    }
    engine::FilePath const layout_path("base:data/gui/editor/experimental/nl2scripteditorwindow.xml");
    load_path(layout_path, true);
}

void NL2ScriptEditorDialog::update_controls() {
    private_vm = script.shared_vm ^ 1;
    Dialog::update_controls();
    update_title();
    update_controls(true);
}

void NL2ScriptEditorDialog::update_title() {
    if (settings_only) {
        set_title_text("Script Settings");
        return;
    }
    if (script_file_path.text.empty()) {
        set_title_text("Script Description Editor");
        return;
    }
    std::string name;
    script_file_path.get_text(name);
    if (name.size() >= LONG_TITLE_LIMIT) {
        engine::FilePath file;
        script_file_path.get_file_name(file.text);
        file.get_text(name);
    }
    std::string title("Script Description Editor - ");
    title.append(name);
    set_title(title);
}

void NL2ScriptEditorDialog::update_controls(bool refreshes_resources) {
    engine::gui::Window* const window = this;
    auto const enabled = !script_file_path.text.empty() || settings_only;
    window->set_view_visible("gui.ok", settings_only);
    window->set_view_visible("gui.cancel", settings_only);
    for (auto const* identifier : {"save.button", "close.button", "new.button", "open.button", "path.textfield", "path.label", "preview.textfield", "preview.label",
                                   "browsepreview.button", "description.textfield", "description.label"}) {
        window->set_view_visible(identifier, !settings_only);
    }
    for (auto const* identifier : {"save.button", "path.textfield", "description.textfield", "preview.textfield", "class.textfield", "classpath.textfield",
                                   "browseclasspath.button", "browsepreview.button", "close.button", "browseclass.button"}) {
        window->set_view_enabled(identifier, enabled);
    }
    auto list = window->find_list_view("resources.list");
    auto has_selection = false;
    if (list.get() != nullptr) {
        if (refreshes_resources) {
            engine::FilePath relative;
            list->clear_items(false);
            std::string text;
            std::string file_text;
            for (auto const& resource : script.resources) {
                if (!resource.second.make_relative(base_path, relative, false)) {
                    relative.assign(resource.second);
                }
                relative.get_text(file_text);
                engine::format_text(text, "'%s' (%s)", resource.first.c_str(), file_text.c_str());
                list->add_text_item(text.c_str(), false);
            }
        }
        has_selection = list->selected_index() != NO_SELECTION;
        list->layout();
    }
    window->set_view_enabled("addresource.button", enabled);
    window->set_view_enabled("removeresource.button", enabled && has_selection);
}

bool NL2ScriptEditorDialog::confirm_close(engine::gui::DialogResult reason) {
    auto const confirmed = Dialog::confirm_close(reason);
    if (!confirmed) {
        return confirmed;
    }
    if (script.class_path.text.empty() && !script.class_name.empty()) {
        script.class_path.assign(base_path);
    }
    script.shared_vm = (private_vm ^ 1) != 0;
    return confirmed;
}

void NL2ScriptEditorDialog::help_requested() {
    HelpBrowser::open_page(!settings_only ? "pages/scriptdescriptioneditor.html" : "pages/addscriptsettings.html");
}

void NL2ScriptEditorDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange->string("description.textfield", &script.description, true);
    exchange->string("class.textfield", &script.class_name, true);
    exchange->path("path.textfield", &script_file_path);
    exchange->check_box("privatevm.checkbox", &private_vm);
    auto const preview_flags = engine::gui::PathFieldFlag::validated;
    exchange->path("preview.textfield", base_path, &script.preview_path, preview_flags);
    auto const class_path_flags = engine::gui::PathFieldFlag::validated;
    exchange->path("classpath.textfield", base_path, &script.class_path, class_path_flags);
    exchange->validate_with_callback("class.textfield", &validate_class_name, nullptr);
}

bool NL2ScriptEditorDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) {
    if (event->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::selection_changed)) {
        return false;
    }
    if (!source->has_identifier("resources.list")) {
        return false;
    }
    update_controls(false);
    return true;
}

bool NL2ScriptEditorDialog::handle_pressed(engine::gui::GUIObject* source) {
    if (source->has_identifier("open.button")) {
        open_script_file();
        return true;
    }
    if (source->has_identifier("close.button")) {
        close_editor();
        return true;
    }
    if (source->has_identifier("save.button")) {
        if (transfer_data(true, nullptr)) {
            engine::JobState job;
            script.write_file(&job, &script_file_path);
            engine::show_job_messages(&job, message_level);
        }
        return true;
    }
    if (source->has_identifier("new.button")) {
        create_script_file();
        return true;
    }
    if (source->has_identifier("browsepreview.button")) {
        browse_preview();
        return true;
    }
    if (source->has_identifier("browseclass.button")) {
        browse_class();
        return true;
    }
    if (source->has_identifier("browseclasspath.button")) {
        browse_class_path();
        return true;
    }
    if (source->has_identifier("addresource.button")) {
        add_resource();
        return true;
    }
    if (source->has_identifier("removeresource.button")) {
        remove_resource();
        return true;
    }
    return false;
}

void NL2ScriptEditorDialog::close_editor() {
    script = Script{};
    script_file_path.clear();
    base_path.clear();
    update_title();
    transfer_data(false, nullptr);
    update_controls(true);
}

void NL2ScriptEditorDialog::open_script_file() {
    std::vector<engine::FilePath> chosen;
    MultiBrowserDialog* browser = nullptr;
    {
        engine::FilePath const empty;
        browser = open_script_browser(false, nullptr, empty, false);
    }
    if (browser->run(&chosen, false) != engine::gui::DialogResult::accepted) {
        return;
    }
    engine::JobState job;
    if (script.load_file(&job, chosen.data())) {
        script_file_path.assign(chosen[0]);
        script_file_path.get_directory(base_path);
    } else {
        script_file_path.clear();
        base_path.clear();
        script = Script{};
    }
    update_title();
    transfer_data(false, nullptr);
    update_controls(true);
    engine::show_job_messages(&job, message_level);
}

void NL2ScriptEditorDialog::create_script_file() {
    engine::FilePath chosen;
    if (!choose_file("New NL2Script File", ".nl2script", "nolimits::browsescriptfile", &script_file_path, script_file_filter(), &chosen, nullptr)) {
        return;
    }
    script = Script{};
    script_file_path.assign(chosen);
    script_file_path.get_directory(base_path);
    update_title();
    transfer_data(false, nullptr);
    update_controls(true);
}

void NL2ScriptEditorDialog::browse_preview() {
    std::vector<engine::FilePath> chosen;
    engine::FilePath current;
    if (has_local_base(base_path)) {
        get_view_path("preview.textfield", base_path, &current);
        if (current.text.empty()) {
            current.assign(base_path);
            current.append_component("preview.jpg");
        }
        chosen.push_back(current);
    }
    MultiBrowserDialog* browser = nullptr;
    if (has_local_base(base_path)) {
        browser = open_texture_browser(base_text.c_str(), &base_path, true, true, true, false);
    } else {
        engine::FilePath const empty;
        browser = open_texture_browser(nullptr, &empty, false, true, true, false);
    }
    if (browser->run(&chosen, false) == engine::gui::DialogResult::accepted) {
        set_view_path("preview.textfield", base_path, chosen[0], false, false);
    }
}

void NL2ScriptEditorDialog::apply_class_file(engine::FilePath const& file) {
    engine::FilePath relative;
    engine::FilePath base;
    base.assign(script.class_path.text.empty() ? base_path : script.class_path);
    if (!file.make_relative(base, relative, false)) {
        return;
    }
    relative.remove_extension();
    relative.get_text(script.class_name);
    engine::nlvm::slashes_to_dots(script.class_name);
}

void NL2ScriptEditorDialog::browse_class() {
    ChosenFiles chosen;
    engine::FilePath start;
    if (has_local_base(base_path)) {
        get_view_path("classpath.textfield", base_path, &start);
        if (start.text.empty()) {
            start.assign(base_path);
        }
    }
    start.append_component("MyScript.nlvm");
    transfer_data(true, "classpath.textfield");
    auto const flags = engine::gui::FileDialogFlag::open | engine::gui::FileDialogFlag::restrict_to_start_path;
    if (choose_files(&flags, "Select nlvm File", nullptr, nullptr, &start, "nlvm File (*.nlvm)|*.nlvm||", &chosen.files, nullptr) != engine::gui::DialogResult::accepted) {
        return;
    }
    apply_class_file(chosen.files.front());
    transfer_data(false, "class.textfield");
}

void NL2ScriptEditorDialog::browse_class_path() {
    engine::FilePath start;
    if (has_local_base(base_path)) {
        get_view_path("classpath.textfield", base_path, &start);
        if (start.text.empty()) {
            start.assign(base_path);
        }
    }
    engine::FilePath chosen;
    if (!choose_folder_dialog("Select Class Path", nullptr, &start, &chosen)) {
        return;
    }
    engine::FilePath relative;
    if (!base_path.make_relative_checked(chosen, relative, false)) {
        return;
    }
    if (chosen.text != script.class_path.text) {
        script.class_name.clear();
    }
    script.class_path.assign(chosen);
    transfer_data(false, "classpath.textfield");
    transfer_data(false, "class.textfield");
}

void NL2ScriptEditorDialog::add_resource() {
    MultiBrowserDialog* browser = nullptr;
    if (has_local_base(base_path)) {
        browser = obtain_file_browser(base_text.c_str(), base_path, true);
    } else {
        engine::FilePath const empty;
        browser = obtain_file_browser(nullptr, empty, false);
    }
    std::vector<engine::FilePath> chosen;
    if (browser->run(&chosen, false) != engine::gui::DialogResult::accepted) {
        return;
    }
    engine::FilePath relative;
    if (!base_path.make_relative_checked(chosen[0], relative, false)) {
        return;
    }
    std::string identifier;
    while (true) {
        auto buttons = RESOURCE_ID_BUTTONS;
        if (!engine::gui::StringEditDialog::show_modal(&buttons, "Resource ID", "ID:", identifier, RESOURCE_ID_MAXIMUM_LENGTH)) {
            return;
        }
        if (script.resources.find(identifier) == script.resources.end()) {
            break;
        }
        auto const used_buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::warning_icon;
        engine::gui::MessageDialog::show_modal(application_name, "ID is already been used", &used_buttons);
    }
    script.resources.emplace(identifier, chosen[0]);
    update_controls(true);
}

void NL2ScriptEditorDialog::remove_resource() {
    auto list = find_list_view("resources.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const selected = list->selected_index();
    if (selected == NO_SELECTION) {
        return;
    }
    auto position = script.resources.begin();
    if (position == script.resources.end()) {
        return;
    }
    for (std::int32_t step = 0; step < selected; ++step) {
        ++position;
        if (position == script.resources.end()) {
            return;
        }
    }
    script.resources.erase(position);
    update_controls(true);
}

}
