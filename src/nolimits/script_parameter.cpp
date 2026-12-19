#include "nolimits/script_collection.hpp"

#include "engine/settings_support.hpp"
#include "engine/string_tools.hpp"
#include "engine/xml.hpp"
#include "nolimits/scene_object_data.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
void ScriptParameter::normalize_enums() {
    if (enums.empty()) {
        return;
    }
    std::vector<std::string> parts;
    engine::split_escaped(',', '\0', enums.c_str(), parts);
    auto const has_text = std::ranges::any_of(parts, [](std::string const& part) {
        return !part.empty();
    });
    if (!has_text) {
        enums.clear();
        return;
    }
    std::int32_t index = 0;
    for (auto& part : parts) {
        if (part.empty()) {
            part = std::to_string(index);
        }
        ++index;
    }
    engine::join_escaped(',', '\0', parts, enums);
}

void ScriptParameter::shrink_main_texts() {
    label.shrink_to_fit();
    description.shrink_to_fit();
    id.shrink_to_fit();
    resource_path.text.shrink_to_fit();
    default_text.shrink_to_fit();
    enums.shrink_to_fit();
}

bool ScriptParameter::parse(engine::JobState&, engine::XMLTagElement const& element, engine::FilePath const& path) {
    std::string text;
    engine::FilePath resolved;
    engine::FilePath base_directory;
    path.get_directory(base_directory);
    auto result = false;
    auto reads_identifier = true;
    if (auto* const type_tag = element.find_tag_element("type")) {
        text.clear();
        type_tag->get_text(text);
        if (text == "int") {
            type = ScriptParameterType::int_value;
            element.get_tag_int32("defaultvalue", default_int);
            element.get_tag_text("enums", enums);
            normalize_enums();
            result = true;
        } else if (text == "bool") {
            type = ScriptParameterType::bool_value;
            element.get_tag_bool("defaultvalue", default_bool_value);
            result = true;
        } else if (text == "double") {
            type = ScriptParameterType::double_value;
            element.get_tag_double("defaultvalue", default_double);
            result = true;
        } else if (text == "string") {
            type = ScriptParameterType::string_value;
            element.get_tag_text("defaultvalue", default_text);
            result = true;
        } else if (text == "coaster") {
            type = ScriptParameterType::coaster;
            default_text.clear();
            result = true;
        } else if (engine::string_equals(text, "trigger")) {
            type = ScriptParameterType::trigger;
            default_text.clear();
            result = true;
        } else if (engine::string_equals(text, "blocksection")) {
            type = ScriptParameterType::block_section;
            default_text.clear();
            result = true;
        } else if (engine::string_equals(text, "specialtrack")) {
            type = ScriptParameterType::special_track;
            default_text.clear();
            result = true;
        } else if (engine::string_equals(text, "resourcepath")) {
            type = ScriptParameterType::resource_any;
            if (type_tag->get_attribute("filetype", text)) {
                if (engine::string_equals(text, "text")) {
                    type = ScriptParameterType::resource_text;
                } else if (engine::string_equals(text, "audio")) {
                    type = ScriptParameterType::resource_audio;
                } else if (engine::string_equals(text, "video")) {
                    type = ScriptParameterType::resource_video;
                }
            }
            if (auto* const default_tag = element.find_tag_element("defaultvalue")) {
                if (default_tag->get_text(text)) {
                    resolved.set_text(text.c_str());
                    base_directory.resolve_relative(resolved, resource_path);
                }
            }
            result = true;
        } else if (engine::string_equals(text, "separator")) {
            reads_identifier = false;
            type = ScriptParameterType::separator;
            result = true;
        } else {
            result = false;
        }
    }
    if (auto* const description_tag = element.find_tag_element("description")) {
        description_tag->get_text(description);
    }
    if (reads_identifier) {
        auto* const identifier_tag = element.find_tag_element("id");
        if (identifier_tag == nullptr) {
            result = false;
        } else {
            identifier_tag->get_text(id);
            result = !id.empty();
        }
    }
    if (auto* const label_tag = element.find_tag_element("label")) {
        label_tag->get_text(label);
    }
    if (auto* const light_tag = element.find_tag_element("lightparam")) {
        text.clear();
        light_tag->get_text(text);
        if (text == "volumeeffect") {
            light_toggle = true;
            element.get_tag_text("lightparamlights", light_name_pattern);
        }
    }
    return result;
}

void ScriptParameter::save(engine::JobState&, engine::FilePath const& base_directory, engine::XMLTagElement* environment) const {
    constexpr std::array<char const*, 4> RESOURCE_FILE_TYPES = {"any", "text", "audio", "video"};
    engine::FilePath relative;
    auto* const parameter_element = environment->add_tag_element("scriptparameter");
    auto writes_identifier = true;
    switch (type) {
    case ScriptParameterType::bool_value:
        parameter_element->add_tag_with_text("type", "bool");
        parameter_element->add_tag_with_bool("defaultvalue", default_bool_value != 0);
        break;
    case ScriptParameterType::int_value:
        parameter_element->add_tag_with_text("type", "int");
        parameter_element->add_tag_with_int32("defaultvalue", default_int);
        if (!enums.empty()) {
            parameter_element->add_tag_with_text_string("enums", enums);
        }
        break;
    case ScriptParameterType::double_value:
        parameter_element->add_tag_with_text("type", "double");
        parameter_element->add_tag_with_double("defaultvalue", default_double);
        break;
    case ScriptParameterType::string_value:
        parameter_element->add_tag_with_text("type", "string");
        parameter_element->add_tag_with_text_string("defaultvalue", default_text);
        break;
    case ScriptParameterType::coaster:
        parameter_element->add_tag_with_text("type", "coaster");
        break;
    case ScriptParameterType::trigger:
        parameter_element->add_tag_with_text("type", "trigger");
        break;
    case ScriptParameterType::block_section:
        parameter_element->add_tag_with_text("type", "blocksection");
        break;
    case ScriptParameterType::special_track:
        parameter_element->add_tag_with_text("type", "specialtrack");
        break;
    case ScriptParameterType::resource_any:
    case ScriptParameterType::resource_text:
    case ScriptParameterType::resource_audio:
    case ScriptParameterType::resource_video: {
        auto* const type_element = parameter_element->add_tag_element("type");
        type_element->add_text_characters("resourcepath");
        auto const file_type_index = static_cast<std::uint32_t>(type) - static_cast<std::uint32_t>(ScriptParameterType::resource_any);
        if (file_type_index < RESOURCE_FILE_TYPES.size()) {
            type_element->add_attribute_text("filetype", RESOURCE_FILE_TYPES[file_type_index]);
        }
        base_directory.relative_path_via_original(resource_path, relative);
        parameter_element->add_tag_with_text_string("defaultvalue", relative.text);
        break;
    }
    case ScriptParameterType::separator:
        parameter_element->add_tag_with_text("type", "separator");
        writes_identifier = false;
        break;
    default:
        break;
    }
    if (light_toggle) {
        parameter_element->add_tag_with_text("lightparam", "volumeeffect");
        parameter_element->add_tag_with_text_string("lightparamlights", light_name_pattern);
    }
    if (writes_identifier && !id.empty()) {
        parameter_element->add_tag_element("id")->add_text(id);
    }
    if (!description.empty()) {
        parameter_element->add_tag_element("description")->add_text(description);
    }
    if (!label.empty()) {
        parameter_element->add_tag_element("label")->add_text(label);
    }
}
}
