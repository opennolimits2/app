#include "nolimits/help_search.hpp"

#include "engine/file_find.hpp"
#include "engine/system.hpp"
#include "engine/utf8_decoder.hpp"
#include "nolimits/main_intern.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {

namespace {

enum class WordCharacter {
    separator,
    ignored,
    letter,
};

bool is_table_separator(std::uint32_t character) {
    return character <= 0x40 || (character >= 0x5b && character <= 0x60) || (character >= 0x7b && character <= 0x80) ||
           (character >= 0x84 && character <= 0x89) || character == 0x8b;
}

WordCharacter classify_character(std::uint32_t character) {
    if (character < 0x30u) {
        return WordCharacter::separator;
    }
    if (character - 0x3au <= 0x51u && is_table_separator(character)) {
        return WordCharacter::separator;
    }
    if ((0xae <= character && character <= 0xbf) || (0xa0 <= character && character <= 0xac) || character == 0x9bu ||
        (0x91 <= character && character <= 0x99)) {
        return WordCharacter::separator;
    }
    if (character == 0xadu) {
        return WordCharacter::ignored;
    }
    return WordCharacter::letter;
}

void add_words(char const* text, std::uint32_t page, SearchIndex& index) {
    std::wstring word;
    engine::Utf8Decoder decoder{.cursor = text};
    for (auto character = decoder.next(); character != 0; character = decoder.next()) {
        switch (classify_character(character)) {
        case WordCharacter::separator:
            if (!word.empty()) {
                index.add_word(page, word);
                word.clear();
            }
            break;
        case WordCharacter::ignored:
            break;
        case WordCharacter::letter:
            word.push_back(static_cast<wchar_t>(character));
            break;
        }
    }
    if (!word.empty()) {
        index.add_word(page, word);
    }
}

void append_found_files(engine::FilePath const& directory, char const* pattern, std::vector<engine::FilePath>& files) {
    auto node = engine::System::find_files(directory, pattern, true);
    while (node.get() != nullptr) {
        if (node->type == engine::FileFindType::file) {
            files.emplace_back().text = node->path;
        }
        node = node->get_next();
    }
}

}

void tokenize_search_text(char const* text, std::vector<std::string>& words) {
    words.clear();
    std::string word;
    for (auto const* cursor = text; *cursor != 0; ++cursor) {
        auto const character = static_cast<std::uint8_t>(*cursor);
        if (character > 0x20) {
            word.push_back(static_cast<char>(character));
            continue;
        }
        if (word.empty()) {
            continue;
        }
        words.push_back(word);
        word.clear();
    }
    if (!word.empty()) {
        words.push_back(word);
    }
}

void list_help_files(engine::FilePath const& directory, engine::FilePath const& excluded, std::vector<engine::FilePath>& files) {
    append_found_files(directory, "*.html", files);
    append_found_files(directory, "*.htm", files);
    auto node = engine::System::find_files(directory, "*", true);
    while (node.get() != nullptr) {
        if (node->type == engine::FileFindType::directory && node->path != excluded.text) {
            engine::FilePath directory;
            directory.text = node->path;
            list_help_files(directory, excluded, files);
        }
        node = node->get_next();
    }
}

void add_element_words(engine::HTMLTagElement const* element, std::uint32_t page, SearchIndex& index) {
    auto const count = static_cast<std::uint32_t>(element->children.size());
    if (count == 0) {
        return;
    }
    std::string alternative;
    for (std::uint32_t position = 0; position != count; ++position) {
        auto* const child = element->children[position].get();
        if (!child->is_text()) {
            auto* const tag = static_cast<engine::HTMLTagElement*>(child);
            add_element_words(tag, page, index);
            if (child->has_name("img") && tag->get_attribute("alt", alternative)) {
                add_words(alternative.c_str(), page, index);
            }
            continue;
        }
        add_words(child->value.c_str(), page, index);
    }
}

}
