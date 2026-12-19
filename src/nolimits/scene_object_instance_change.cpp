#include "nolimits/scene_object_instance_change.hpp"

#include "engine/file_path.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/change_scenery_object_properties_command.hpp"
#include "nolimits/editor_import_export_commands.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_data.hpp"
#include "nolimits/script_parameter_value.hpp"
#include "nolimits/script_value_storage.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

namespace nolimits {
namespace {
constexpr std::uint32_t USER_COLOR_SLOT_COUNT = 16;

constexpr std::size_t MAXIMUM_USER_TEXTURES = 16;
}

void SceneObjectInstanceChange::read_custom_colors(engine::XMLTagElement* instance_tag) {
    auto color_tags = instance_tag->tag_elements("custom_color");
    while (auto* const color_tag = color_tags.next()) {
        std::int32_t slot = -1;
        if (!color_tag->get_int32_attribute("slot", slot)) {
            continue;
        }
        if (static_cast<std::uint32_t>(slot) >= USER_COLOR_SLOT_COUNT) {
            continue;
        }
        if (!color_tag->get_color(colors[static_cast<std::size_t>(slot)].color)) {
            continue;
        }
        colors[static_cast<std::size_t>(slot)].enabled = true;
    }
}

void SceneObjectInstanceChange::read_script_parameters(engine::XMLTagElement* instance_tag, NLSceneObject* scene_object,
                                                       engine::FilePath const& directory) {
    auto parameters = instance_tag->tag_elements("scriptparameter");
    std::string path_text;
    std::string key;
    while (auto* const parameter_tag = parameters.next()) {
        if (!parameter_tag->get_attribute("id", key)) {
            continue;
        }
        if (key.empty()) {
            continue;
        }
        auto const* const definition = scene_object->data.scripts.find_parameter(&key);
        if (definition == nullptr) {
            continue;
        }
        ScriptValueStorage scope;
        auto& value = *scope.get();
        auto parsed = false;
        auto const type = definition->type;
        if (type == ScriptParameterType::bool_value) {
            bool bool_value = false;
            parsed = parameter_tag->get_tag_bool("bool_value", bool_value);
            value.bool_value = bool_value;
        } else if (type == ScriptParameterType::int_value) {
            parsed = parameter_tag->get_tag_int32("int_value", value.integer_value);
        } else if (type == ScriptParameterType::double_value) {
            parsed = parameter_tag->get_tag_double("double_value", value.double_value);
        } else if (type >= ScriptParameterType::string_value && type <= ScriptParameterType::special_track) {
            parsed = parameter_tag->get_tag_text("string_value", value.string_value);
        } else if (type >= ScriptParameterType::resource_any && type <= ScriptParameterType::resource_video) {
            path_text.clear();
            if (parameter_tag->get_tag_text("resourcepath_value", path_text)) {
                engine::FilePath relative;
                relative.text = path_text;
                if (relative.is_local_path(true)) {
                    directory.resolve_relative(relative, value.path_value);
                    parsed = value.path_value.text.c_str() != nullptr;
                }
            }
        }
        if (parsed) {
            script_parameters.emplace(key, value);
        }
    }
}

void SceneObjectInstanceChange::read_user_textures(engine::XMLTagElement* instance_tag, engine::FilePath const& directory) {
    auto textures = instance_tag->tag_elements("usertexture");
    while (auto* const texture_tag = textures.next()) {
        std::int32_t index = 0;
        auto const found = texture_tag->get_int32_attribute("index", index);
        if (!(found && static_cast<std::uint32_t>(index) < MAXIMUM_USER_TEXTURES)) {
            continue;
        }
        std::string text;
        if (!texture_tag->get_tag_text("path", text)) {
            continue;
        }
        engine::FilePath relative;
        relative.text = text;
        if (!relative.is_local_path(true)) {
            continue;
        }
        directory.resolve_relative(relative, relative);
        if (relative.text.c_str() == nullptr) {
            continue;
        }
        if (user_texture_paths.empty()) {
            user_texture_paths.resize(MAXIMUM_USER_TEXTURES);
        }
        user_texture_paths[static_cast<std::size_t>(index)].assign(relative);
    }
}
}
