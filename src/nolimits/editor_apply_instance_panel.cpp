#include "nolimits/editor_track_panels.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_combo_box_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/change_scenery_object_properties_command.hpp"
#include "nolimits/main.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance_change.hpp"
#include "nolimits/unit_system.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <string>

namespace nolimits {
namespace {

bool matches_coaster_name(Park* park, std::string const& text) {
    for (auto const& coaster : park->coasters) {
        if (coaster->name() == text) {
            return true;
        }
    }
    return false;
}

}

template <typename Matches>
void Editor::resolve_reference_parameter(engine::gui::Window* panel, char const* identifier, std::int32_t chosen,
                                           ScriptParameterValue* value, Matches matches) {
    value->string_value.clear();
    auto combo = panel->find_combo_box_view(identifier);
    if (combo.get() == nullptr) {
        return;
    }
    if (chosen < 1 || chosen >= static_cast<std::int32_t>(combo->list->items.size())) {
        value->string_value.clear();
        return;
    }
    {
        auto item = combo->list->item(chosen);
        value->string_value = item->text;
    }
    if (park == nullptr || !matches(park.get(), value->string_value)) {
        value->string_value.clear();
    }
}

void Editor::read_script_parameter(engine::gui::Window* panel, std::int32_t parameter_index, ScriptParameterType type, ScriptParameterValue* value) {
    std::array<char, 0x100> identifier;
    std::string text;
    std::int32_t chosen_integer = 0;
    double number = 0.0;
    switch (type) {
    case ScriptParameterType::bool_value:
        std::snprintf(identifier.data(), identifier.size(), "scriptparam%d.checkbox", parameter_index);
        panel->get_view_boolean(identifier.data(), &value->bool_value);
        break;
    case ScriptParameterType::int_value: {
        std::snprintf(identifier.data(), identifier.size(), "scriptparam%d.textfield", parameter_index);
        auto found = panel->get_view_integer(identifier.data(), &chosen_integer);
        if (!found) {
            std::snprintf(identifier.data(), identifier.size(), "scriptparam%denum.combobox", parameter_index);
            found = panel->get_view_integer(identifier.data(), &chosen_integer);
        }
        if (found) {
            value->integer_value = chosen_integer;
        }
        break;
    }
    case ScriptParameterType::double_value:
        std::snprintf(identifier.data(), identifier.size(), "scriptparam%d.textfield", parameter_index);
        if (panel->get_view_numeric(identifier.data(), &number)) {
            value->double_value = number;
        }
        break;
    case ScriptParameterType::string_value:
        std::snprintf(identifier.data(), identifier.size(), "scriptparam%d.textfield", parameter_index);
        if (panel->get_view_string(identifier.data(), &text)) {
            value->string_value = text;
        }
        break;
    case ScriptParameterType::coaster:
        std::snprintf(identifier.data(), identifier.size(), "scriptparam%d.combobox", parameter_index);
        if (panel->get_view_integer(identifier.data(), &chosen_integer)) {
            resolve_reference_parameter(panel, identifier.data(), chosen_integer, value, matches_coaster_name);
        }
        break;
    case ScriptParameterType::trigger:
        std::snprintf(identifier.data(), identifier.size(), "scriptparam%d.combobox", parameter_index);
        if (panel->get_view_integer(identifier.data(), &chosen_integer)) {
            resolve_reference_parameter(panel, identifier.data(), chosen_integer, value, matches_trigger_path);
        }
        break;
    case ScriptParameterType::block_section:
        std::snprintf(identifier.data(), identifier.size(), "scriptparam%d.combobox", parameter_index);
        if (panel->get_view_integer(identifier.data(), &chosen_integer)) {
            resolve_reference_parameter(panel, identifier.data(), chosen_integer, value, matches_block_path);
        }
        break;
    case ScriptParameterType::special_track:
        std::snprintf(identifier.data(), identifier.size(), "scriptparam%d.combobox", parameter_index);
        if (panel->get_view_integer(identifier.data(), &chosen_integer)) {
            resolve_reference_parameter(panel, identifier.data(), chosen_integer, value, matches_special_track_path);
        }
        break;
    case ScriptParameterType::resource_any:
    case ScriptParameterType::resource_text:
    case ScriptParameterType::resource_audio:
    case ScriptParameterType::resource_video:
        std::snprintf(identifier.data(), identifier.size(), "scriptparam%d.textfield", parameter_index);
        if (panel->get_view_string(identifier.data(), &text)) {
            engine::FilePath path;
            path.set_text(text.c_str());
            {
                auto const park_path = park_file_path();
                park_path.resolve_relative(path, path);
            }
            value->path_value.assign_moved(path);
        }
        break;
    default:
        break;
    }
}

}
