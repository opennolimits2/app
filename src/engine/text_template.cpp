#include "engine/text_template.hpp"

#include <cstdint>
#include <string>
#include <utility>

namespace engine {


void TextTemplate::set(char const* key, char const* text, TextTemplateMode mode) {
    std::string const name(key);
    auto const found = values.find(name);
    if (found != values.end() && has_flag(found->second.mode, TextTemplateMode::locked)) {
        return;
    }
    values.try_emplace(name, TextTemplateValue{.text = text, .mode = mode});
}

void TextTemplate::render(std::string& text) const {
    std::string const source = std::exchange(text, std::string());
    std::string name;
    auto in_variable = false;
    auto in_braces = false;
    auto const append_value = [&] {
        auto const found = values.find(name);
        if (found != values.end()) {
            text.append(found->second.text);
        }
        name.clear();
    };
    for (auto const* position = source.c_str(); *position != '\0'; ++position) {
        auto const character = *position;
        if (character == '}') {
            if (!in_variable) {
                text.push_back(character);
                continue;
            }
            if (in_braces) {
                in_braces = false;
                if (name.empty()) {
                    continue;
                }
                append_value();
                in_variable = false;
                continue;
            }
            if (!name.empty()) {
                append_value();
            }
            text.push_back(character);
            in_variable = false;
            continue;
        }
        if (character == '{') {
            if (!in_variable) {
                text.push_back(character);
                continue;
            }
            if (name.empty()) {
                in_braces = true;
                continue;
            }
            append_value();
            text.push_back(character);
            in_braces = false;
            in_variable = false;
            continue;
        }
        if (character == '$') {
            if (in_variable && !name.empty()) {
                append_value();
                in_braces = false;
            }
            in_variable = true;
            continue;
        }
        if (!in_variable) {
            text.push_back(character);
            continue;
        }
        if (character == '_' || static_cast<std::uint8_t>(character - 'a') < 26 || static_cast<std::uint8_t>(character - 'A') < 26 ||
            (static_cast<std::uint8_t>(character - '0') <= 9 && !name.empty())) {
            name.push_back(character);
            continue;
        }
        if (!name.empty()) {
            append_value();
        }
        text.push_back(character);
        in_braces = false;
        in_variable = false;
    }
    if (in_variable && !name.empty()) {
        append_value();
    }
}

}
