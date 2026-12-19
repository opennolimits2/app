#include "nolimits/editor_import_export_commands.hpp"

#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/locale_scope.hpp"
#include "engine/text_format.hpp"
#include "engine/xml.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/scene_object_user_color.hpp"
#include "nolimits/scene_object_data.hpp"
#include "nolimits/script_parameter_value.hpp"
#include "nolimits/terrain_layer_values.hpp"
#include "nolimits/water_texture_settings.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace nolimits {
namespace {
constexpr std::uint8_t SCENE_OBJECT_HAS_PARAMETER_DEFINITIONS = 0x8;
constexpr std::uint32_t USER_COLOR_SLOT_COUNT = 16;
constexpr std::size_t MAXIMUM_USER_TEXTURES = 16;

struct PathLess {
    bool operator()(engine::FilePath const& left, engine::FilePath const& right) const {
        return left.text < right.text;
    }
};

bool any_instance_selected(Park* park) {
    for (auto const& instance : park->scene_object_instances) {
        if (instance == nullptr) {
            continue;
        }
        if (instance->pick_selected(0)) {
            return true;
        }
    }
    return false;
}

void collect_object_paths(Park* park, bool all_instances, std::vector<engine::FilePath>& object_paths) {
    for (auto const& instance : park->scene_object_instances) {
        if (instance == nullptr) {
            continue;
        }
        if (!all_instances && !instance->pick_selected(0)) {
            continue;
        }
        auto const& path = instance->scene_object->path;
        auto known = false;
        for (auto const& candidate : object_paths) {
            if (candidate.text == path.text) {
                known = true;
                break;
            }
        }
        if (known) {
            continue;
        }
        object_paths.push_back(path);
    }
}

void write_relative_path(engine::FilePath const& directory, engine::FilePath const& path, engine::FilePath& relative) {
    if (directory.relative_path_to(path, relative, true)) {
        return;
    }
    relative.assign(path);
}

}

void SceneObjectInstance::write_script_parameters(engine::XMLTagElement* instance_tag, engine::FilePath const& directory) {
    auto* const instance_scripts = scripts.get();
    if (instance_scripts == nullptr) {
        return;
    }
    auto const& parameters = instance_scripts->script_parameters;
    if (parameters.empty()) {
        return;
    }
    auto* const object = scene_object.get();
    for (auto const& [parameter_name, value] : parameters) {
        if ((object->load_flags & SCENE_OBJECT_HAS_PARAMETER_DEFINITIONS) == 0) {
            continue;
        }
        auto const* const definition = object->data.scripts.find_parameter(&parameter_name);
        if (definition == nullptr) {
            continue;
        }
        auto* const parameter_tag = instance_tag->add_tag_element("scriptparameter");
        parameter_tag->add_attribute("id", parameter_name);
        auto const type = definition->type;
        if (type == ScriptParameterType::bool_value) {
            parameter_tag->add_tag_with_bool("bool_value", value.bool_value);
        } else if (type == ScriptParameterType::int_value) {
            parameter_tag->add_tag_with_int32("int_value", value.integer_value);
        } else if (type == ScriptParameterType::double_value) {
            parameter_tag->add_tag_with_double("double_value", value.double_value);
        } else if (type >= ScriptParameterType::string_value && type <= ScriptParameterType::special_track) {
            parameter_tag->add_tag_with_text_string("string_value", value.string_value);
        } else if (type >= ScriptParameterType::resource_any && type <= ScriptParameterType::resource_video) {
            engine::FilePath relative;
            write_relative_path(directory, value.path_value, relative);
            parameter_tag->add_tag_with_text_string("resourcepath_value", relative.text);
        }
    }
}

void SceneObjectInstance::write_user_textures(engine::XMLTagElement* instance_tag, engine::FilePath const& directory) {
    auto* const object = scene_object.get();
    if ((object->load_flags & SCENE_OBJECT_HAS_PARAMETER_DEFINITIONS) == 0) {
        return;
    }
    auto const slot_total = std::min<std::uint64_t>(object->data.user_texture_slots.size(), MAXIMUM_USER_TEXTURES);
    for (std::uint32_t slot = 0; slot != static_cast<std::uint32_t>(slot_total); ++slot) {
        auto const* const texture = user_texture_path(slot);
        if (texture == nullptr) {
            continue;
        }
        if (texture->text.empty()) {
            continue;
        }
        engine::FilePath relative;
        write_relative_path(directory, *texture, relative);
        auto* const texture_tag = instance_tag->add_tag_element("usertexture");
        texture_tag->add_int32_attribute("index", static_cast<std::int32_t>(slot));
        texture_tag->add_tag_with_text_string("path", relative.text);
    }
}

void SceneObjectInstance::write_instance(engine::XMLTagElement* scenery, std::string const& object_identifier, engine::FilePath const& directory) {
    auto* const object = scene_object.get();
    auto* const instance_tag = scenery->add_tag_element("instance");
    instance_tag->add_attribute("object", object_identifier);
    auto const& instance_name_text = instance_name(this);
    if (!instance_name_text.empty()) {
        instance_tag->add_tag_with_text_string("name", instance_name_text);
    }
    instance_tag->add_tag_vector3("pos", translation);
    instance_tag->add_tag_vector3("scale", scale);
    instance_tag->add_tag_vector3("rot", rotation);
    if (has_flag(flags, SceneObjectInstanceFlag::locked)) {
        instance_tag->add_tag_element("lock");
    }
    if (is_placed()) {
        instance_tag->add_tag_element("lock_on_terrain");
    }
    if (has_flag(flags, SceneObjectInstanceFlag::dims_in_tunnel)) {
        instance_tag->add_tag_element("dim_tunnel");
    }
    if (has_flag(flags, SceneObjectInstanceFlag::hidden)) {
        instance_tag->add_tag_element("hide");
    }
    for (std::uint32_t slot = 0; slot != USER_COLOR_SLOT_COUNT; ++slot) {
        if (!user_color_enabled(slot)) {
            continue;
        }
        if ((object->load_flags & SCENE_OBJECT_HAS_PARAMETER_DEFINITIONS) == 0) {
            continue;
        }
        if (object->data.user_color(static_cast<std::int32_t>(slot)) == nullptr) {
            continue;
        }
        auto* const color_tag = instance_tag->add_color_tag("custom_color", false, user_color(slot));
        color_tag->add_int32_attribute("slot", static_cast<std::int32_t>(slot));
    }
    write_script_parameters(instance_tag, directory);
    write_user_textures(instance_tag, directory);
}

void export_scenery(Park* park) {
    engine::FilePath chosen_path;
    std::string default_name;
    default_name.append("park_scenery.xml");
    auto accepted = false;
    {
        engine::FilePath default_path;
        default_path.text = default_name;
        accepted = choose_file("Export Scenery to XML File", ".xml", "41757812-888b-4772-b33c-f5bfcad2fa03", &default_path, "XML file (*.xml)|*.xml||",
                               &chosen_path, nullptr);
    }
    if (!accepted) {
        return;
    }
    engine::ClassicLocaleScope const locale;
    engine::JobState job;
    engine::XMLDocumentScope document_scope;
    auto& document = document_scope.document;
    std::string object_identifier_text;
    engine::FilePath directory = chosen_path;
    directory.reduce_to_directory();
    std::map<std::uint64_t, std::string> unused_identifiers;
    document.latin1 = false;
    auto* const root = document.create_root("root");
    auto* const scenery = root->add_tag_element("scenery");
    std::vector<engine::FilePath> object_paths;
    std::map<engine::FilePath, std::string, PathLess> object_identifiers;
    auto const all_instances = !any_instance_selected(park);
    collect_object_paths(park, all_instances, object_paths);
    std::int32_t object_index = 0;
    for (auto const& path : object_paths) {
        auto* const object_tag = scenery->add_tag_element("object");
        engine::FilePath relative;
        write_relative_path(directory, path, relative);
        engine::format_text(object_identifier_text, "%d", object_index);
        object_tag->add_attribute("id", object_identifier_text);
        object_identifiers.try_emplace(path, object_identifier_text);
        object_tag->add_attribute("path", relative.text);
        ++object_index;
    }
    for (auto const& instance : park->scene_object_instances) {
        if (instance == nullptr) {
            continue;
        }
        if (!all_instances && !instance->pick_selected(0)) {
            continue;
        }
        auto const found = object_identifiers.find(instance->scene_object->path);
        if (found == object_identifiers.end()) {
            continue;
        }
        instance->write_instance(scenery, found->second, directory);
    }
    document.format("  ");
    document.save_with_backup(job, chosen_path, nullptr);
}
}
