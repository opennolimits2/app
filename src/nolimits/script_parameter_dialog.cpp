#include "nolimits/script_parameter_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/editor_track_panels.hpp"
#include "nolimits/main.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/nl2_script_parameter_dialog.hpp"
#include "nolimits/script_parameter_option_list.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
namespace {

std::int32_t option_index(std::vector<ScriptParameterOption> const& options, std::uint32_t value) {
    if (options.empty()) {
        return -1;
    }
    std::int32_t index = 0;
    for (auto const& option : options) {
        if (option.value == value) {
            return index;
        }
        ++index;
    }
    index = 0;
    for (auto const& option : options) {
        if (option.is_default) {
            return index;
        }
        ++index;
    }
    return -1;
}

std::uint8_t option_value(std::vector<ScriptParameterOption> const& options, std::int32_t index) {
    if (index >= 0 && static_cast<std::uint64_t>(index) < options.size()) {
        return options[index].value;
    }
    for (auto const& option : options) {
        if (option.is_default) {
            return option.value;
        }
    }
    return 0;
}
}

template <typename Value>
void ScriptParameterOptionList::exchange_option(engine::gui::DataExchange* exchange, char const* name, Value& value) const {
    auto key = static_cast<std::uint32_t>(value);
    for (auto const& alias : aliases) {
        if (alias.from == key) {
            key = alias.to;
            break;
        }
    }
    auto index = option_index(options, key);
    exchange->integer(name, &index);
    value = static_cast<Value>(option_value(options, index));
}

void NL2ScriptParameterDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange->string("label.textfield", &parameter.label, true);
    exchange->validate_string_length_effect("label.textfield", 1, true);
    exchange->string("description.textfield", &parameter.description, true);
    types.exchange_option(exchange, "type.combobox", parameter.type);
    exchange->string("id.textfield", &parameter.id, true);
    if (parameter.type != ScriptParameterType::separator) {
        exchange->validate_string_length_effect("id.textfield", 1, true);
        if (parameter.type == ScriptParameterType::bool_value) {
            exchange->check_box("bool.checkbox", &parameter.default_bool_value);
        }
        if (parameter.type == ScriptParameterType::int_value) {
            exchange->integer("int.textfield", &parameter.default_int);
            exchange->string("enums.textfield", &parameter.enums, true);
        }
        if (parameter.type == ScriptParameterType::double_value) {
            exchange->double_value("double.textfield", &parameter.default_double);
        }
        if (parameter.type == ScriptParameterType::string_value) {
            exchange->string("string.textfield", &parameter.default_text, false);
        }
    }
    exchange->string("lights.textfield", &parameter.light_name_pattern, true);
    lights.exchange_option(exchange, "lightparam.combobox", parameter.light_toggle);
    if (parameter.type >= ScriptParameterType::resource_any && parameter.type <= ScriptParameterType::resource_video) {
        auto const path_flags = engine::gui::PathFieldFlag::validated;
        exchange->path("path.textfield", base_path, &parameter.resource_path, path_flags);
    }
}

void NL2ScriptParameterDialog::browse_resource() {
    std::int32_t index = 0;
    if (!get_view_integer("type.combobox", &index)) {
        return;
    }
    auto* const browser = open_file_browser(base_text.c_str(), base_path, static_cast<ScriptParameterType>(option_value(types.options, index)));
    std::vector<engine::FilePath> chosen;
    if (browser->run(&chosen, false) != engine::gui::DialogResult::accepted) {
        return;
    }
    engine::FilePath relative;
    if (!base_path.make_relative_checked(chosen[0], relative, false)) {
        return;
    }
    parameter.resource_path.assign(chosen[0]);
    transfer_data(false, "path.textfield");
}
}
