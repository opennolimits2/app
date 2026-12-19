#include "engine/properties.hpp"

#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/locale_scope.hpp"
#include "engine/string_tools.hpp"
#include "engine/text_format.hpp"
#include "engine/xml.hpp"
#include "engine/xml_element.hpp"
#include "engine/xml_tag_iterator.hpp"

#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace engine {

namespace {

constexpr std::size_t NUMBER_BUFFER_SIZE = 0x80;

bool matches_lowercase(char character, char lowercase) {
    return (static_cast<std::uint8_t>(character) | 0x20) == static_cast<std::uint8_t>(lowercase);
}

}

std::string const* Properties::find(std::string const& key) const {
    auto const found = values.find(key);
    if (found == values.end()) {
        return nullptr;
    }
    return &found->second;
}

std::string const* Properties::find_by_name(char const* key) const {
    if (key == nullptr) {
        return nullptr;
    }
    auto const found = values.find(key);
    if (found == values.end()) {
        return nullptr;
    }
    return &found->second;
}

bool Properties::get_text_by_name(char const* key, std::string& text) const {
    if (key == nullptr) {
        return false;
    }
    auto const found = values.find(key);
    if (found == values.end()) {
        return false;
    }
    text = found->second;
    return true;
}

bool Properties::get_double_by_name(char const* key, double& value) const {
    if (key == nullptr) {
        return false;
    }
    auto const found = values.find(key);
    if (found == values.end()) {
        return false;
    }
    auto failed = true;
    ClassicLocaleScope const scope;
    auto const parsed = to_double(found->second.c_str(), &failed);
    if (failed) {
        return false;
    }
    value = parsed;
    return true;
}

bool Properties::get_float(std::string const& key, float& value) const {
    auto const found = values.find(key);
    if (found == values.end()) {
        return false;
    }
    auto failed = true;
    double parsed = 0;
    {
        ClassicLocaleScope const scope;
        parsed = to_double(found->second.c_str(), &failed);
    }
    if (failed) {
        return false;
    }
    value = static_cast<float>(parsed);
    return true;
}

bool Properties::get_float_by_name(char const* key, float& value) const {
    double parsed = 0;
    auto const found = get_double_by_name(key, parsed);
    if (found) {
        value = static_cast<float>(parsed);
    }
    return found;
}

bool Properties::get_int32(std::string const& key, std::int32_t& value) const {
    auto const found = values.find(key);
    if (found == values.end()) {
        return false;
    }
    std::int32_t parsed = 0;
    if (std::sscanf(found->second.c_str(), "%i", &parsed) != 1) {
        return false;
    }
    value = parsed;
    return true;
}

bool Properties::get_int32_by_name(char const* key, std::int32_t& value) const {
    if (key == nullptr) {
        return false;
    }
    auto const found = values.find(key);
    if (found == values.end()) {
        return false;
    }
    std::int32_t parsed = 0;
    if (std::sscanf(found->second.c_str(), "%i", &parsed) != 1) {
        return false;
    }
    value = parsed;
    return true;
}

bool Properties::get_int64_by_name(char const* key, std::int64_t& value) const {
    if (key == nullptr) {
        return false;
    }
    auto const found = values.find(key);
    if (found == values.end()) {
        return false;
    }
    value = std::strtoll(found->second.c_str(), nullptr, 10);
    return true;
}

bool Properties::get_bool(std::string const& key, bool& value) const {
    return parse_bool(find(key), value);
}

bool Properties::get_bool_by_name(char const* key, bool& value) const {
    return parse_bool(find_by_name(key), value);
}

bool Properties::get_color_by_name(char const* key, PackedColor& color) const {
    if (key == nullptr) {
        return false;
    }
    std::string const name(key);
    auto const found = values.find(name);
    if (found == values.end()) {
        return false;
    }
    std::int32_t parsed = 0;
    if (std::sscanf(found->second.c_str(), "%i", &parsed) != 1) {
        return false;
    }
    color.channels = static_cast<std::uint32_t>(parsed);
    return true;
}

bool Properties::parse_bool(std::string const* text, bool& value) {
    if (text == nullptr) {
        return false;
    }
    auto const* characters = text->data();
    if (text->size() == 5) {
        if (!matches_lowercase(characters[0], 'f') || !matches_lowercase(characters[1], 'a') || !matches_lowercase(characters[2], 'l') ||
            !matches_lowercase(characters[3], 's') || !matches_lowercase(characters[4], 'e')) {
            return false;
        }
        value = false;
        return true;
    }
    if (text->size() != 4) {
        return false;
    }
    if (!matches_lowercase(characters[0], 't') || !matches_lowercase(characters[1], 'r') || !matches_lowercase(characters[2], 'u') ||
        !matches_lowercase(characters[3], 'e')) {
        return false;
    }
    value = true;
    return true;
}

void Properties::set_text(std::string const& key, char const* text) {
    if (key.empty()) {
        return;
    }
    if (text == nullptr) {
        values.erase(key);
        return;
    }
    if (values.find(key) != values.end()) {
        values.erase(key);
    }
    values.emplace(key, text);
}

void Properties::set_string(std::string const& key, std::string const& text) {
    if (key.empty()) {
        return;
    }
    if (values.find(key) != values.end()) {
        values.erase(key);
    }
    values.emplace(key, text);
}

void Properties::set_string_by_name(char const* key, std::string const& text) {
    if (key == nullptr) {
        return;
    }
    set_string(std::string(key), text);
}

void Properties::set_double(std::string const& key, double value) {
    ClassicLocaleScope const scope;
    std::string text;
    format_text(text, "%g", value);
    set_string(key, text);
}

void Properties::set_double_by_name(char const* key, double value) {
    if (key == nullptr) {
        return;
    }
    set_double(std::string(key), value);
}

void Properties::set_int32(std::string const& key, std::int32_t value) {
    std::array<char, NUMBER_BUFFER_SIZE> text{};
    std::snprintf(text.data(), text.size(), "%d", value);
    set_text(key, text.data());
}

void Properties::set_int32_by_name(char const* key, std::int32_t value) {
    if (key == nullptr) {
        return;
    }
    set_int32(std::string(key), value);
}

void Properties::set_int64(std::string const& key, std::int64_t value) {
    std::string text;
    format_text(text, "%" PRId64, value);
    set_string(key, text);
}

void Properties::set_int64_by_name(char const* key, std::int64_t value) {
    if (key == nullptr) {
        return;
    }
    set_int64(std::string(key), value);
}

void Properties::set_bool(std::string const& key, bool value) {
    set_text(key, value ? "true" : "false");
}

void Properties::set_bool_by_name(char const* key, bool value) {
    if (key == nullptr) {
        return;
    }
    set_bool(std::string(key), value);
}

void Properties::set_color_by_name(char const* key, PackedColor color) {
    if (key == nullptr) {
        return;
    }
    set_int32(std::string(key), static_cast<std::int32_t>(color.channels));
}

bool Properties::load_properties(JobState& job_state, FilePath const& path, std::int32_t const& flags, FilePath const* fallback_path) {
    values.clear();
    XMLDocument document;
    auto const ignore_missing_file = (static_cast<std::uint32_t>(flags) & static_cast<std::uint32_t>(PropertiesLoadFlag::ignore_missing_file)) != 0;
    auto not_found = false;
    auto error = document.load_with_fallback(job_state, path, not_found, fallback_path);
    auto loaded = false;
    if (error == nullptr) {
        std::uint32_t const copied_flags = static_cast<std::uint32_t>(flags);
        loaded = from_xml(job_state, path, document, copied_flags);
    } else if (!not_found || !ignore_missing_file) {
        job_state.add_error_object("Cannot load properties", error);
    }
    error.reset();
    return loaded;
}

bool Properties::load(JobState& job_state, FilePath const& path, std::int32_t const& flags, FilePath const& fallback_path) {
    return load_properties(job_state, path, flags, &fallback_path);
}

bool Properties::load_without_fallback(JobState& job_state, FilePath const& path, std::int32_t const& flags) {
    return load_properties(job_state, path, flags, nullptr);
}

bool Properties::load_file(JobState& job_state, File* file, std::uint32_t const& flags) {
    values.clear();
    if (file == nullptr) {
        return false;
    }
    XMLDocument document;
    auto error = document.load(file);
    auto loaded = false;
    if (error == nullptr) {
        auto const& path = file->path();
        auto const copied_flags = flags;
        loaded = from_xml(job_state, path, document, copied_flags);
    } else if (file->exists() || (flags & static_cast<std::uint32_t>(PropertiesLoadFlag::ignore_missing_file)) == 0) {
        job_state.add_error_object("Cannot load properties", error);
    }
    error.reset();
    return loaded;
}

bool Properties::from_xml(JobState& job_state, FilePath const& path, XMLDocument const& document, std::uint32_t const& flags) {
    std::string name;
    std::string value;
    values.clear();
    auto const* root = document.root.get();
    if (root == nullptr) {
        return false;
    }
    auto const warn_duplicates = (flags & static_cast<std::uint32_t>(PropertiesLoadFlag::warn_duplicates)) != 0;
    if (root->name != "root") {
        return false;
    }
    auto const* properties = root->find_tag_element("properties");
    if (properties == nullptr) {
        return false;
    }
    auto property_iterator = properties->tag_elements("property");
    while (auto const* property = property_iterator.next()) {
        name.clear();
        value.clear();
        XMLTagIterator child_iterator = {
            .position = property->children.data(),
            .end = property->children.data() + property->children.size(),
            .name = nullptr,
        };
        while (auto const* child = child_iterator.next()) {
            if (child->name == "name") {
                if (auto const* text = child->text()) {
                    name = *text;
                }
                continue;
            }
            if (child->name == "value") {
                if (auto const* text = child->text()) {
                    value = *text;
                }
            }
        }
        if (name.empty()) {
            continue;
        }
        if (warn_duplicates && values.find(name) != values.end()) {
            job_state.add_path_error_formatted(path, "Key already existing: %s", name.c_str());
            continue;
        }
        if (values.find(name) != values.end()) {
            values.erase(name);
        }
        values.emplace(name, value);
    }
    return true;
}

void Properties::to_xml(XMLDocument& document) const {
    document.latin1 = false;
    auto* root = document.create_root("root");
    auto* properties = root->add_tag_element("properties");
    for (auto const& [key, text] : values) {
        auto* property = properties->add_tag_element("property");
        property->add_tag_element("name")->add_text(key);
        property->add_tag_element("value")->add_text(text);
    }
    document.format("  ");
}

bool Properties::save_file(JobState& job_state, File* file) const {
    XMLDocument document;
    to_xml(document);
    auto error = document.save(file);
    auto const saved = error == nullptr;
    if (!saved) {
        job_state.add_error_object("Cannot save properties", error);
        error.reset();
    }
    return saved;
}

bool Properties::save(JobState& job_state, FilePath const& path, FilePath const* previous_path) const {
    XMLDocumentScope scope;
    to_xml(scope.document);
    return scope.document.save_with_backup(job_state, path, previous_path);
}

}
