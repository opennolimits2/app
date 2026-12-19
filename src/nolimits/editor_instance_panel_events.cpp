#include "nolimits/editor_track_panels.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/park.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace nolimits {
namespace {
constexpr std::size_t SCRIPT_PREFIX_LENGTH = 11;
constexpr std::size_t TEXTURE_PREFIX_LENGTH = 7;
constexpr std::size_t BUTTON_SUFFIX_LENGTH = 7;
constexpr std::size_t CUSTOM_COLOR_COUNT = 16;
constexpr std::array CHECKBOX_IDENTIFIERS = {"dimtunnel.checkbox", "lockinstance.checkbox", "hide.checkbox", "lockonterrain.checkbox",
                                             "uniformscale.checkbox"};
constexpr std::array TEXT_IDENTIFIERS = {"entityname.textfield", "posx.textfield", "posy.textfield", "posz.textfield", "scalex.textfield",
                                         "scaley.textfield",     "scalez.textfield", "rotx.textfield", "roty.textfield", "rotz.textfield"};

}

template <typename Identifiers>
bool Editor::has_any_identifier(engine::gui::GUIObject* source, Identifiers const& identifiers) {
    for (auto const* identifier : identifiers) {
        if (source->has_identifier(identifier)) {
            return true;
        }
    }
    return false;
}

bool Editor::handle_instance_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    auto* const editor = this;
    if (input_blocked()) {
        return false;
    }
    auto const& identifier = source->identifier;
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        if (has_prefix_and_suffix(identifier, "scriptparam", ".button")) {
            std::string const number(identifier, SCRIPT_PREFIX_LENGTH, identifier.size() - BUTTON_SUFFIX_LENGTH);
            editor->choose_script_parameter_file(std::atoi(number.c_str()));
            return true;
        }
        if (engine::starts_with(identifier.c_str(), "usertex") && engine::ends_with(identifier, ".button")) {
            std::string const number(identifier, TEXTURE_PREFIX_LENGTH, identifier.size() - BUTTON_SUFFIX_LENGTH);
            editor->choose_user_texture(std::atoi(number.c_str()));
            return true;
        }
        if (source->has_identifier("browsescopath.button")) {
            if (!filling_instance_panel && park != nullptr && park->single_selected_scene_object_instance(nullptr) != nullptr) {
                replace_selected_scene_objects();
            }
            return true;
        }
        return false;
    }
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        if (has_any_identifier(source, CHECKBOX_IDENTIFIERS) || has_prefix_and_suffix(identifier, "scriptparam", ".checkbox")) {
            editor->apply_instance_panel();
            return true;
        }
        return false;
    }
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::integer_value_changed)) {
        if (has_prefix_and_suffix(identifier, "scriptparam", ".combobox")) {
            editor->apply_instance_panel();
            return true;
        }
        return false;
    }
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::edit_committed)) {
        if (has_any_identifier(source, TEXT_IDENTIFIERS) || has_prefix_and_suffix(identifier, "scriptparam", ".textfield") ||
            has_prefix_and_suffix(identifier, "usertex", ".textfield")) {
            editor->apply_instance_panel();
            return true;
        }
        return false;
    }
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::foreground_color_changed)) {
        for (std::int32_t index = 0; index != static_cast<std::int32_t>(CUSTOM_COLOR_COUNT); ++index) {
            std::array<char, 0x100> color_identifier;
            std::snprintf(color_identifier.data(), color_identifier.size(), "customcolor%d.color", index);
            if (source->has_identifier(color_identifier.data())) {
                editor->apply_instance_panel();
                return true;
            }
        }
        return false;
    }
    return false;
}
}
