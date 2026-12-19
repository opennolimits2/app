#include "nolimits/nl2_script_parameter_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/main.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/script_parameter_dialog.hpp"
#include "nolimits/script_parameter_option_list.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
namespace {
template <typename Value>
void add_option(std::vector<ScriptParameterOption>& options, char const* text, Value value, bool is_default) {
    auto& option = options.emplace_back();
    option.text.assign(text);
    option.value = static_cast<std::uint8_t>(value);
    option.is_default = is_default;
}

struct UpdatingGuard {
    bool& flag;

    ~UpdatingGuard() {
        flag = false;
    }
};
}

void NL2ScriptParameterDialog::fill_combo(char const* name, std::vector<ScriptParameterOption> const& options) {
    auto combo = find_combo_box_view(name);
    if (combo.get() == nullptr) {
        return;
    }
    combo->clear_items(false);
    for (auto const& option : options) {
        combo->add_item(option.text.c_str(), false);
    }
    combo->refresh_items();
}

NL2ScriptParameterDialog::NL2ScriptParameterDialog(bool has_base, char const* new_base_text, engine::FilePath const* new_base_path) {
    if (has_base) {
        base_text.assign(new_base_text);
        base_path.assign(*new_base_path);
    } else {
        base_text.assign("Script Base");
    }
    add_option(types.options, "bool", ScriptParameterType::bool_value, true);
    add_option(types.options, "int", ScriptParameterType::int_value, false);
    add_option(types.options, "double", ScriptParameterType::double_value, false);
    add_option(types.options, "String", ScriptParameterType::string_value, false);
    add_option(types.options, "Coaster", ScriptParameterType::coaster, false);
    add_option(types.options, "Trigger", ScriptParameterType::trigger, false);
    add_option(types.options, "Block Section", ScriptParameterType::block_section, false);
    add_option(types.options, "Special Track", ScriptParameterType::special_track, false);
    add_option(types.options, "Text File", ScriptParameterType::resource_text, false);
    add_option(types.options, "Audio File", ScriptParameterType::resource_audio, false);
    add_option(types.options, "Video File", ScriptParameterType::resource_video, false);
    add_option(types.options, "File", ScriptParameterType::resource_any, false);
    add_option(lights.options, "none", 0, true);
    add_option(lights.options, "Volume Effect Enable", 1, false);
    engine::FilePath const layout_path("base:data/gui/editor/experimental/nl2scriptparameterwindow.xml");
    load_path(layout_path, true);
}

NL2ScriptParameterDialog::~NL2ScriptParameterDialog() = default;

void NL2ScriptParameterDialog::update_controls() {
    fill_combo("type.combobox", types.options);
    fill_combo("lightparam.combobox", lights.options);
    Dialog::update_controls();
    update_type_controls();
}

void NL2ScriptParameterDialog::update_type_controls() {
    if (updating_controls) {
        return;
    }
    updating_controls = true;
    UpdatingGuard const guard{updating_controls};
    auto* const window = this;
    transfer_data(true, "type.combobox");
    transfer_data(true, "lightparam.combobox");
    auto const type = parameter.type;
    auto const id_visible = type != ScriptParameterType::separator;
    auto const text_visible = type >= ScriptParameterType::string_value && type <= ScriptParameterType::special_track;
    auto const is_double = type == ScriptParameterType::double_value;
    auto const is_string = type == ScriptParameterType::string_value;
    auto const file_visible = type >= ScriptParameterType::resource_any && type <= ScriptParameterType::resource_video;
    auto const is_integer = type == ScriptParameterType::int_value;
    auto const is_boolean = type == ScriptParameterType::bool_value || type > ScriptParameterType::separator;
    window->set_view_visible("id.textfield", id_visible);
    window->set_view_visible("bool.checkbox", is_boolean);
    window->set_view_visible("int.textfield", is_integer);
    window->set_view_visible("double.textfield", is_double);
    window->set_view_visible("string.textfield", text_visible);
    window->set_view_visible("path.textfield", file_visible);
    window->set_view_visible("browse.button", file_visible);
    window->set_view_visible("enums.label", is_integer);
    window->set_view_visible("enums.textfield", is_integer);
    window->set_view_enabled("bool.checkbox", is_boolean);
    window->set_view_enabled("int.textfield", is_integer);
    window->set_view_enabled("double.textfield", is_double);
    window->set_view_enabled("string.textfield", is_string);
    if (!is_string) {
        window->set_view_string("string.textfield", "");
    }
    window->set_view_enabled("path.textfield", file_visible);
    window->set_view_enabled("browse.button", file_visible);
    window->set_view_enabled("enums.textfield", is_integer);
    if (!is_integer) {
        window->set_view_string("enums.textfield", "");
    }
    auto lights_visible = parameter.light_toggle;
    if (!is_boolean) {
        window->set_view_string("lights.textfield", "");
        if (parameter.light_toggle) {
            parameter.light_toggle = false;
            transfer_data(false, "lightparam.combobox");
        }
        lights_visible = false;
    }
    window->set_view_enabled("lightparam.combobox", is_boolean);
    window->set_view_visible("lights.textfield", lights_visible);
    window->set_view_visible("lights.label", lights_visible);
}

bool NL2ScriptParameterDialog::confirm_close(engine::gui::DialogResult reason) {
    auto const confirmed = Dialog::confirm_close(reason);
    if (confirmed) {
        parameter.normalize_enums();
    }
    return confirmed;
}

bool NL2ScriptParameterDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) {
    if (event->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::combo_selection_changed)) {
        return false;
    }
    if (!source->has_identifier("type.combobox") && !source->has_identifier("lightparam.combobox")) {
        return false;
    }
    update_type_controls();
    return true;
}

bool NL2ScriptParameterDialog::handle_pressed(engine::gui::GUIObject* source) {
    auto const pressed = source->has_identifier("browse.button");
    if (pressed) {
        browse_resource();
    }
    return pressed;
}
}
