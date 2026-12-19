#include "engine/settings_support.hpp"

#include "engine/string_tools.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {

void split_escaped(char separator, char escape, char const* text, std::vector<std::string>& parts) {
    parts.clear();
    if (separator == 0 || separator == escape) {
        return;
    }
    std::string part;
    auto const* cursor = text;
    for (auto character = *cursor; character != 0; character = *cursor) {
        auto const* const next = cursor + 1;
        if (character == separator) {
            parts.push_back(part);
            part.clear();
            cursor = next;
            continue;
        }
        if (character == escape) {
            if (*next == 0) {
                break;
            }
            part.push_back(*next);
            cursor = cursor + 2;
            continue;
        }
        part.push_back(character);
        cursor = next;
    }
    if (!part.empty()) {
        parts.push_back(part);
    }
}

void join_escaped(char separator, char escape, std::vector<std::string> const& parts, std::string& text) {
    text.clear();
    if (separator == 0 || separator == escape) {
        return;
    }
    for (std::size_t index = 0; index < parts.size(); ++index) {
        if (index != 0) {
            text.push_back(separator);
        }
        for (auto const character : parts[index]) {
            if (character == escape || character == separator) {
                text.push_back(escape);
            }
            text.push_back(character);
        }
    }
}

void join_file_paths(std::size_t count, FilePath const* paths, bool, std::string& text) {
    text.clear();
    auto separate = false;
    for (std::size_t index = 0; index < count; ++index) {
        if (paths[index].text.empty()) {
            continue;
        }
        if (separate) {
            text.push_back('\n');
        }
        std::string entry;
        paths[index].get_text(entry);
        trim(entry);
        text.append(entry.data(), entry.size());
        separate = true;
    }
}

void parse_file_paths(std::string const& text, bool, bool semicolon_separated, std::vector<FilePath>& paths) {
    FilePath path;
    paths.clear();
    std::string entry;
    auto const* cursor = text.c_str();
    while (true) {
        auto const character = static_cast<std::uint8_t>(*cursor++);
        auto const separator = character == 0 || character == '\n' || (semicolon_separated && character == ';');
        if (!separator) {
            entry.push_back(static_cast<char>(character));
            continue;
        }
        trim(entry);
        if (!entry.empty()) {
            path.set_text(entry.c_str());
            paths.push_back(path);
            entry.clear();
        }
        if (character == 0) {
            return;
        }
    }
}

}
