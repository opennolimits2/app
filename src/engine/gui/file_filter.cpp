#include "engine/gui/file_filter.hpp"

#include "engine/string_tools.hpp"
#include "engine/wildcard.hpp"

#include <string>
#include <vector>

namespace engine::gui {
bool FileFilter::matches(FilePath const& path) const {
    for (auto const& pattern : patterns) {
        if (wildcard_match(path.text.c_str(), pattern.c_str(), true)) {
            return true;
        }
    }
    return false;
}

void FileFilter::parse(char const* filter_text, std::vector<FileFilter>& filters) {
    std::string description;
    std::vector<std::string> patterns;
    std::string pattern;
    filters.clear();
    auto flush_pattern = [&] {
        trim(pattern);
        if (pattern.empty()) {
            return;
        }
        patterns.push_back(pattern);
        pattern.clear();
    };
    bool in_description = true;
    bool previous_was_separator = false;
    for (; *filter_text != 0; ++filter_text) {
        auto const character = *filter_text;
        auto const is_separator = character == '|';
        if (is_separator && previous_was_separator) {
            break;
        }
        previous_was_separator = is_separator;
        if (is_separator && in_description) {
            in_description = false;
        } else if (is_separator) {
            flush_pattern();
            if (!patterns.empty()) {
                filters.emplace_back(description, patterns);
                patterns.clear();
            }
            description.clear();
            in_description = true;
        } else if (in_description) {
            description.push_back(character);
        } else if (character == ';') {
            flush_pattern();
        } else {
            pattern.push_back(character);
        }
    }
}
}
