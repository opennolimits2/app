#include "nolimits/used_pack.hpp"

#include "engine/file.hpp"
#include "engine/log_function.hpp"
#include "engine/string_tools.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/packages.hpp"
#include "nolimits/settings.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
namespace {
constexpr std::size_t MINIMUM_LOCATOR_LENGTH = 5;

constexpr std::size_t MINIMUM_NAME_LENGTH = 3;

constexpr std::int32_t MINIMUM_LOCATOR_SEPARATORS = 2;

bool is_package_name_character(char character) {
    switch (character) {
    case '/':
    case '\\':
    case ':':
    case '$':
    case '*':
    case '?':
    case '"':
    case '\'':
    case '<':
    case '>':
    case '\n':
    case '\r':
    case '\t':
        return false;
    default:
        return true;
    }
}

bool complies_locator_naming_convention(std::string const& locator) {
    if (locator.size() < MINIMUM_LOCATOR_LENGTH) {
        return false;
    }
    std::int32_t part_length = 0;
    std::int32_t separators = 0;
    for (auto const character : locator) {
        if (character != '.') {
            ++part_length;
            continue;
        }
        if (part_length == 0) {
            return false;
        }
        part_length = 0;
        ++separators;
    }
    return separators >= MINIMUM_LOCATOR_SEPARATORS && part_length != 0;
}

bool accepts_package_name(std::string const& root_text, std::string const& name) {
    if (name.size() < MINIMUM_NAME_LENGTH) {
        engine::log_at_level(engine::LogLevel::warning)("%s: Package name too short: '%s'\n", root_text.c_str(), name.c_str());
        return false;
    }
    if (!std::all_of(name.begin(), name.end(), is_package_name_character)) {
        engine::log_at_level(engine::LogLevel::warning)(
            "%s: Invalid character in package name, not allowed characters are: / \\ : $ * ? \" ' < > LF CR TAB", root_text.c_str());
        return false;
    }
    return true;
}
}

bool UsedPack::accepts_locator(std::string const& root_text) {
    auto& locator = identifier;
    if (locator.size() < MINIMUM_LOCATOR_LENGTH) {
        engine::log_at_level(engine::LogLevel::warning)("%s: Package locator too short: '%s'\n", root_text.c_str(), locator.c_str());
        return false;
    }
    auto const valid_characters = std::all_of(locator.begin(), locator.end(), [](char character) {
        return character == '.' || character == '_' || (character >= '0' && character <= '9') || (character >= 'a' && character <= 'z') ||
               (character >= 'A' && character <= 'Z');
    });
    if (!valid_characters) {
        engine::log_at_level(engine::LogLevel::warning)("%s: Invalid character in package locator, allowed characters are: _,.,[0-9],[a-z],[A-Z]",
                                              root_text.c_str());
    }
    engine::to_lower(locator);
    if (!valid_characters) {
        return false;
    }
    if (locator == "base" || locator == "park") {
        engine::log_at_level(engine::LogLevel::warning)("%s: Package locator '%s' from package '%s' is not allowed. It is a reserved name.\n", root_text.c_str(),
                                              identifier.c_str(), name.c_str());
        return false;
    }
    if (locator == "intern") {
        return true;
    }
    if (!complies_locator_naming_convention(locator)) {
        engine::log_at_level(engine::LogLevel::warning)("%s: Package locator '%s' from package '%s' does not comply naming convention.\nNaming convention: "
                                              "packagename.domain.tld\nE.g: TexturePack1.nolimitscoaster.com\n",
                                              root_text.c_str(), locator.c_str(), name.c_str());
        return false;
    }
    return true;
}

bool UsedPack::accepts(engine::XMLTagElement const& package_element, std::string const& root_text) {
    auto complete = true;
    if (auto const* locator_tag = package_element.find_tag_element("locator")) {
        locator_tag->get_text(identifier);
    } else {
        engine::log_at_level(engine::LogLevel::warning)("%s: Missing locator tag\n", root_text.c_str());
        complete = false;
    }
    if (auto const* name_tag = package_element.find_tag_element("name")) {
        name_tag->get_text(name);
    } else {
        engine::log_at_level(engine::LogLevel::warning)("%s: Missing name tag\n", root_text.c_str());
        complete = false;
    }
    auto const* install_hint_tag = package_element.find_tag_element("installhint");
    if (install_hint_tag == nullptr) {
        engine::log_at_level(engine::LogLevel::warning)("%s: Missing installhint tag\n", root_text.c_str());
        return false;
    }
    install_hint_tag->get_text(install_hint);
    return complete && accepts_locator(root_text) && accepts_package_name(root_text, name);
}

void UsedPack::parse_links(engine::XMLTagElement const& package_element, std::string const& root_text, std::string& downloadable_content_text,
                           std::vector<PackageAlias>& aliases, std::vector<PackageLink>& links) const {
    std::string file_text;
    std::string library_entry_text;
    std::string target_text;
    engine::FilePath file_path;
    engine::FilePath target_path;
    auto iterator = package_element.tag_elements("link");
    while (auto const* link = iterator.next()) {
        if (!link->get_attribute("file", file_text) || !link->get_attribute("libentry", library_entry_text)) {
            continue;
        }
        file_path.assign_string(file_text);
        if (file_path.text.c_str()[0] == '/' || file_path.protocol_separator() != -1) {
            engine::log_at_level(engine::LogLevel::warning)("%s: locators or absolute paths are not valid for links. Link will be ignored.\n", root_text.c_str());
            continue;
        }
        auto demo = false;
        auto no_demo = false;
        auto developer_only = false;
        link->get_bool_attribute("demo", demo);
        link->get_bool_attribute("nodemo", no_demo);
        if (!link->get_bool_attribute("devonly", developer_only)) {
            link->get_bool_attribute("devOnly", developer_only);
        }
        if (demo || (developer_only && !developer_mode())) {
            continue;
        }
        auto const downloadable_content = link->get_attribute("dlc", downloadable_content_text);
        file_path.set_protocol(identifier.c_str());
        links.emplace_back();
        auto& added = links.back();
        added.library_entry = library_entry_text;
        added.file.assign(file_path);
        added.downloadable_content = downloadable_content;
        link->get_attribute("synonym", added.synonym);
        link->get_attribute("tags", added.tags);
        if (link->get_attribute("target", target_text)) {
            target_path.assign_string(target_text);
            add_package_alias(aliases, file_path, target_path);
            continue;
        }
        if (!link->get_attribute("aliasToBase", target_text)) {
            continue;
        }
        if (identifier != "intern") {
            engine::log_at_level(engine::LogLevel::warning)("%s: aliasToBase is not valid for non intern package. Attribute will be ignored.\n",
                                                  root_text.c_str());
            continue;
        }
        if (engine::compare_case_insensitive_utf8(target_text.c_str(), "true") != 0) {
            continue;
        }
        target_path.assign_string(file_text);
        target_path.set_protocol("base");
        add_package_alias(aliases, file_path, target_path);
    }
}
}
