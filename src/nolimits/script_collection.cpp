#include "nolimits/script_collection.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/job_messages.hpp"
#include "engine/text_format.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/coaster_properties_dialog.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/nl2_script_parameter_dialog.hpp"
#include "nolimits/scene_object_data.hpp"
#include "nolimits/script.hpp"
#include "nolimits/script_browser.hpp"
#include "nolimits/script_editor_dialog.hpp"
#include "nolimits/script_settings.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {

bool ScriptCollection::has_parameter_with_id(std::string const& id) const {
    for (auto const& existing : parameters) {
        if (existing.id == id) {
            return true;
        }
    }
    return false;
}

void ScriptCollection::clear() {
    scripts.clear();
    script_files.clear();
    parameters.clear();
}

void ScriptCollection::load(engine::JobState& job, engine::XMLTagElement const& element, engine::FilePath const& path) {
    engine::XMLTagIterator iterator;
    std::string text;
    engine::FilePath resolved;
    engine::FilePath base_directory;
    path.get_directory(base_directory);
    clear();
    iterator = element.tag_elements("scriptfile");
    while (auto* const tag = iterator.next()) {
        if (!tag->get_text(text) || text.empty()) {
            std::string path_text;
            path.get_text(path_text);
            engine::add_job_warning_formatted(job, "%s: Invalid <script> tag found, old-style <script> tag???", path_text.c_str());
            continue;
        }
        resolved.set_text(text.c_str());
        base_directory.resolve_relative(resolved, resolved);
        script_files.emplace_back(resolved);
    }
    iterator = element.tag_elements("script");
    while (auto* const tag = iterator.next()) {
        Script script;
        if (script.parse(job, *tag, path)) {
            scripts.emplace_back(script);
        }
    }
    iterator = element.tag_elements("scriptparameter");
    while (auto* const tag = iterator.next()) {
        ScriptParameter parameter;
        if (!parameter.parse(job, *tag, path)) {
            continue;
        }
        if (!parameter.id.empty() && has_parameter_with_id(parameter.id)) {
            continue;
        }
        parameters.emplace_back(parameter);
    }
}

void ScriptCollection::assign(ScriptCollection const& source) {
    if (this == &source) {
        return;
    }
    scripts.assign(source.scripts.begin(), source.scripts.end());
    script_files.assign(source.script_files.begin(), source.script_files.end());
    auto const* const first = source.parameters.data();
    assign_script_parameters(parameters, first, first + source.parameters.size());
}

ScriptParameter const* ScriptCollection::find_parameter(std::string const* name) const {
    for (auto const& parameter : parameters) {
        if (parameter.id == *name) {
            return &parameter;
        }
    }
    return nullptr;
}

void ScriptCollection::shrink_to_fit() {
    scripts.shrink_to_fit();
    for (auto& script : scripts) {
        script.shrink_texts();
    }
    script_files.shrink_to_fit();
    for (auto& path : script_files) {
        path.text.shrink_to_fit();
    }
    parameters.shrink_to_fit();
    for (auto& parameter : parameters) {
        parameter.shrink_main_texts();
    }
}

void ScriptCollection::save(engine::JobState& job, engine::XMLTagElement* environment, engine::FilePath const& base_directory) const {
    engine::FilePath relative;
    for (auto const& script_file : script_files) {
        auto* const script_file_element = environment->add_tag_element("scriptfile");
        base_directory.relative_path_via_original(script_file, relative);
        script_file_element->add_text(relative.text);
    }
    for (auto const& script : scripts) {
        script.save(job, base_directory, environment);
    }
    for (auto const& parameter : parameters) {
        parameter.save(job, base_directory, environment);
    }
}

void ScriptCollection::update_script_buttons(engine::gui::Window* window, engine::FilePath const& base, bool keeps_selection) {
    auto list = window->find_list_view("scripts.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const selected = list->selected_index();
    auto const base_present = !base.text.empty();
    auto const removable = base_present ? keeps_selection && selected != -1 : false;
    window->set_view_enabled("removescript.button", removable);
    auto const editable_base = base_present && keeps_selection;
    auto settings_enabled = false;
    if (editable_base && selected != -1) {
        settings_enabled = static_cast<std::uint64_t>(static_cast<std::int64_t>(selected)) < scripts.size();
    }
    window->set_view_enabled("scriptsettings.button", settings_enabled);
    window->set_view_enabled("addscriptdesc.button", keeps_selection);
    window->set_view_enabled("addscriptdescfile.button", keeps_selection);
    list->set_enabled(keeps_selection);
}

void ScriptCollection::fill_script_list(engine::gui::Window* window, engine::FilePath const& base, std::int32_t selection, bool keeps_selection) {
    engine::FilePath relative;
    auto list = window->find_list_view("scripts.list");
    if (list.get() == nullptr) {
        return;
    }
    list->clear_items(false);
    for (auto const& script : scripts) {
        list->add_text_item(script.class_name.c_str(), false);
    }
    for (auto const& file : script_files) {
        base.relative_path_via_original(file, relative);
        std::string text;
        relative.get_text(text);
        list->add_text_item(text.c_str(), false);
    }
    list->set_selected_index(selection, false);
    list->layout();
    update_script_buttons(window, base, keeps_selection);
}

namespace {
constexpr std::int32_t NO_SELECTION = -1;

void copy_parameter_fields(ScriptParameter& target, ScriptParameter const& source) {
    target.label = source.label;
    target.description = source.description;
    target.id = source.id;
    target.enums = source.enums;
    target.light_name_pattern = source.light_name_pattern;
    target.resource_path.assign(source.resource_path);
    target.default_text = source.default_text;
    target.default_double = source.default_double;
    target.default_int = source.default_int;
    target.default_bool_value = source.default_bool_value;
    target.type = source.type;
    target.light_toggle = source.light_toggle;
}

void append_file_parameter_text(std::string& text, ScriptParameter const& parameter, engine::FilePath const& base, char const* label) {
    text.append(label);
    engine::FilePath relative;
    base.relative_path_via_original(parameter.resource_path, relative);
    text.append(relative.text);
}

NL2ScriptParameterDialog* construct_parameter_dialog(char const* base_text, engine::FilePath const& base) {
    return new NL2ScriptParameterDialog(true, base_text, &base);
}
}

bool ScriptCollection::add_description(engine::gui::Window* window, char const* base_text, engine::FilePath const& base) {
    auto* const created = new NL2ScriptEditorDialog(true, base_text, &base);
    engine::IntrusivePointer<NL2ScriptEditorDialog> const editor{created};
    auto const answer = created->run_modal();
    if (answer == engine::gui::DialogResult::accepted) {
        scripts.emplace_back(created->script);
        fill_script_list(window, base, static_cast<std::int32_t>(scripts.size()) - 1, true);
    }
    return answer == engine::gui::DialogResult::accepted;
}

bool ScriptCollection::add_description_file(engine::gui::Window* window, char const* base_text, engine::FilePath const& base) {
    std::vector<engine::FilePath> chosen;
    MultiBrowserDialog* browser = nullptr;
    if (base.text[0] == '/' || base.protocol_separator() == -1) {
        browser = open_script_browser(true, base_text, base, true);
    } else {
        engine::FilePath const empty;
        browser = open_script_browser(true, nullptr, empty, false);
    }
    auto const answer = browser->run(&chosen, false);
    if (answer != engine::gui::DialogResult::accepted || chosen.empty()) {
        return false;
    }
    engine::FilePath relative;
    auto const relative_found = base.make_relative_checked(chosen.front(), relative, false);
    if (!relative_found) {
        return relative_found;
    }
    script_files.emplace_back(chosen.front());
    auto const count = static_cast<std::int32_t>(scripts.size() + script_files.size());
    fill_script_list(window, base, count - 1, true);
    return relative_found;
}

void ScriptCollection::remove_selected_script(engine::gui::Window* window, engine::FilePath const& base) {
    auto list = window->find_list_view("scripts.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const selected = list->selected_index();
    if (selected == NO_SELECTION) {
        return;
    }
    auto const index = static_cast<std::uint64_t>(static_cast<std::int64_t>(selected));
    auto const script_count = static_cast<std::uint64_t>(scripts.size());
    if (index < script_count) {
        scripts.erase(scripts.begin() + index);
    } else {
        auto const file_index = index - script_count;
        if (script_files.size() > file_index) {
            script_files.erase(script_files.begin() + file_index);
        }
    }
    fill_script_list(window, base, NO_SELECTION, true);
}

bool ScriptCollection::edit_selected_script(engine::gui::Window* window, char const* base_text, engine::FilePath const& base) {
    auto list = window->find_list_view("scripts.list");
    if (list.get() == nullptr) {
        return false;
    }
    auto const selected = list->selected_index();
    if (selected < 0) {
        return false;
    }
    if (static_cast<std::uint32_t>(selected) >= scripts.size()) {
        return false;
    }
    auto* const created = new NL2ScriptEditorDialog(true, base_text, &base);
    engine::IntrusivePointer<NL2ScriptEditorDialog> const editor{created};
    created->script = scripts[static_cast<std::uint32_t>(selected)];
    auto const accepted = created->run_modal() == engine::gui::DialogResult::accepted;
    if (accepted) {
        scripts[static_cast<std::uint32_t>(selected)] = created->script;
        fill_script_list(window, base, selected, true);
    }
    return accepted;
}

void ScriptCollection::update_parameter_buttons(engine::gui::Window* window, engine::FilePath const& base, bool keeps_selection) {
    auto list = window->find_list_view("scriptparameter.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const selected = list->selected_index();
    auto const base_present = !base.text.empty();
    window->set_view_enabled("removescriptparameter.button", base_present ? keeps_selection && selected != NO_SELECTION : false);
    auto const parameter_count = static_cast<std::uint64_t>(parameters.size());
    auto const editable = base_present && keeps_selection;
    auto settings_enabled = false;
    if (editable && selected != NO_SELECTION) {
        settings_enabled = parameter_count > static_cast<std::uint64_t>(static_cast<std::int64_t>(selected));
    }
    window->set_view_enabled("scriptparametersettings.button", settings_enabled);
    auto up_enabled = false;
    if (editable && selected > 0) {
        up_enabled = parameter_count > static_cast<std::uint32_t>(selected);
    }
    window->set_view_enabled("scriptparameterup.button", up_enabled);
    auto down_enabled = false;
    if (editable && selected >= 0) {
        down_enabled = static_cast<std::uint64_t>(static_cast<std::uint32_t>(selected)) + 1 < parameter_count;
    }
    window->set_view_enabled("scriptparameterdown.button", down_enabled);
    window->set_view_enabled("addscriptparameter.button", editable);
    list->set_enabled(editable);
}

void ScriptCollection::fill_parameter_list(engine::gui::Window* window, engine::FilePath const& base, std::int32_t selection, bool keeps_selection) {
    auto list = window->find_list_view("scriptparameter.list");
    if (list.get() == nullptr) {
        return;
    }
    list->clear_items(false);
    std::string text;
    for (auto const& parameter : parameters) {
        text = parameter.id;
        switch (static_cast<ScriptParameterType>(parameter.type)) {
        case ScriptParameterType::bool_value:
            text.append(": bool (default=");
            text.append(parameter.default_bool_value == 0 ? "false)" : "true)");
            break;
        case ScriptParameterType::string_value:
            text.append(": String (default=");
            text.append(parameter.default_text);
            text.push_back(')');
            break;
        case ScriptParameterType::resource_video:
            append_file_parameter_text(text, parameter, base, ": VideoFile (default=");
            text.push_back(')');
            break;
        case ScriptParameterType::int_value:
            text.append(": int (default=");
            text.append(std::to_string(parameter.default_int));
            text.push_back(')');
            break;
        case ScriptParameterType::double_value:
            text.append(": double (default=");
            text.append(engine::formatted_text("%f", parameter.default_double));
            text.push_back(')');
            break;
        case ScriptParameterType::trigger:
            text.append(": Trigger");
            break;
        case ScriptParameterType::block_section:
            text.append(": Block Section");
            break;
        case ScriptParameterType::special_track:
            text.append(": Special Track");
            break;
        case ScriptParameterType::resource_any:
            append_file_parameter_text(text, parameter, base, ": File (default=");
            text.push_back(')');
            break;
        case ScriptParameterType::resource_text:
            append_file_parameter_text(text, parameter, base, ": TextFile (default=");
            text.push_back(')');
            break;
        case ScriptParameterType::resource_audio:
            append_file_parameter_text(text, parameter, base, ": AudioFile (default=");
            text.push_back(')');
            break;
        case ScriptParameterType::separator:
            text.assign("Separator");
            break;
        case ScriptParameterType::coaster:
            text.append(": Coaster");
            break;
        default:
            break;
        }
        list->add_text_item(text.c_str(), false);
    }
    list->set_selected_index(selection, false);
    list->layout();
    update_parameter_buttons(window, base, keeps_selection);
}

bool ScriptCollection::add_parameter(engine::gui::Window* window, char const* base_text, engine::FilePath const& base) {
    auto* const created = construct_parameter_dialog(base_text, base);
    engine::IntrusivePointer<NL2ScriptParameterDialog> const editor{created};
    if (created->run_modal() != engine::gui::DialogResult::accepted) {
        return false;
    }
    if (has_parameter_with_id(created->parameter.id)) {
        auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::error_icon;
        engine::gui::MessageDialog::show_modal("Invalid ID", "The ID is already existing", &buttons);
        return false;
    }
    parameters.emplace_back(created->parameter);
    fill_parameter_list(window, base, static_cast<std::int32_t>(parameters.size()) - 1, true);
    return true;
}

void ScriptCollection::remove_selected_parameter(engine::gui::Window* window, engine::FilePath const& base) {
    auto list = window->find_list_view("scriptparameter.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const selected = list->selected_index();
    if (selected == NO_SELECTION) {
        return;
    }
    auto const index = static_cast<std::uint64_t>(static_cast<std::int64_t>(selected));
    if (parameters.size() > index) {
        parameters.erase(parameters.begin() + index);
    }
    fill_parameter_list(window, base, NO_SELECTION, true);
}

bool ScriptCollection::edit_selected_parameter(engine::gui::Window* window, char const* base_text, engine::FilePath const& base) {
    auto list = window->find_list_view("scriptparameter.list");
    if (list.get() == nullptr) {
        return false;
    }
    auto const selected = list->selected_index();
    if (selected < 0) {
        return false;
    }
    auto const index = static_cast<std::uint32_t>(selected);
    if (parameters.size() <= index) {
        return false;
    }
    auto* const created = construct_parameter_dialog(base_text, base);
    engine::IntrusivePointer<NL2ScriptParameterDialog> const editor{created};
    copy_parameter_fields(created->parameter, parameters[index]);
    auto const accepted = created->run_modal() == engine::gui::DialogResult::accepted;
    if (accepted) {
        copy_parameter_fields(parameters[index], created->parameter);
        fill_parameter_list(window, base, selected, true);
    }
    return accepted;
}

bool ScriptCollection::move_selected_parameter(engine::gui::Window* window, engine::FilePath const& base, std::int32_t offset) {
    auto list = window->find_list_view("scriptparameter.list");
    if (list.get() == nullptr) {
        return false;
    }
    auto const selected = list->selected_index();
    if (selected < 0) {
        return false;
    }
    auto const index = static_cast<std::uint32_t>(selected);
    auto const parameter_count = parameters.size();
    if (parameter_count <= index) {
        return false;
    }
    if (offset == 0) {
        return false;
    }
    auto const target = index + static_cast<std::uint32_t>(offset);
    if (static_cast<std::int32_t>(target) < 0) {
        return false;
    }
    if (parameter_count <= target) {
        return false;
    }
    {
        auto* const parameters = this->parameters.data();
        ScriptParameter moved(std::move(parameters[index]));
        parameters[index] = std::move(parameters[target]);
        parameters[target] = std::move(moved);
    }
    fill_parameter_list(window, base, NO_SELECTION, true);
    list->set_selected_index(static_cast<std::int32_t>(target), true);
    return true;
}
}
