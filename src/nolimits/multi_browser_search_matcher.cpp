#include "nolimits/multi_browser_search_matcher.hpp"

#include "engine/gui/file_filter.hpp"
#include "engine/settings_support.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/multi_browser.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace nolimits {
void MultiBrowserSearchMatcher::split_words(std::string& source, std::vector<std::string>& words) {
    for (auto& character : source) {
        if (static_cast<unsigned char>(character) <= ' ') {
            character = ' ';
        }
    }
    engine::split_escaped(' ', 0, source.c_str(), words);
    for (auto& word : words) {
        engine::to_lower(word);
    }
}

void MultiBrowserSearchMatcher::add_unique_words() {
    split_words(text, candidate_words);
    for (auto const& word : candidate_words) {
        if (std::find(entry_words.begin(), entry_words.end(), word) == entry_words.end()) {
            entry_words.push_back(word);
        }
    }
}

float MultiBrowserSearchMatcher::score(MultiBrowserEntryDescription const& description, std::vector<std::string> const& query_words,
                                       engine::gui::FileFilter const* file_filter) {
    if (file_filter != nullptr && !file_filter->matches(description.path)) {
        return 0.0f;
    }
    entry_words.clear();
    candidate_words.clear();
    text = description.name;
    engine::trim(text);
    if (!text.empty()) {
        split_words(text, entry_words);
    }
    path.assign(description.path);
    path.remove_extension();
    text.clear();
    path.get_file_name(text);
    engine::trim(text);
    add_unique_words();
    text = description.tags;
    engine::trim(text);
    if (!text.empty()) {
        add_unique_words();
    }
    auto result = 0.0f;
    for (auto const& word : entry_words) {
        auto const word_length = word.size();
        for (auto const& query_word : query_words) {
            auto const query_length = query_word.size();
            if (query_length == word_length) {
                if (word == query_word) {
                    result += 1.0f;
                }
                continue;
            }
            if (query_length > word_length) {
                continue;
            }
            auto const ratio = static_cast<float>(query_length) / static_cast<float>(word_length);
            if (word.compare(0, query_length, query_word) == 0) {
                result += ratio * 0.5f;
            }
            auto const last_offset = word_length - query_length;
            for (std::size_t offset = 1; offset <= last_offset; ++offset) {
                if (word.compare(offset, query_length, query_word) == 0) {
                    result += ratio * (offset == last_offset ? 0.35f : 0.2f);
                }
            }
        }
    }
    return result;
}
}
