#include "engine/html_element.hpp"

#include "engine/html_tag_element.hpp"
#include "engine/log_function.hpp"
#include "engine/string_tools.hpp"
#include "engine/utf8_decoder.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <string>

namespace engine {

bool HTMLElement::is_named(char const* name) const {
    return compare_case_insensitive_utf8(value.c_str(), name) == 0;
}

HTMLTagElement* HTMLElement::as_tag() {
    return static_cast<HTMLTagElement*>(this);
}

void HTMLElement::write_indentation(std::int32_t depth) {
    for (std::int32_t level = 0; level < depth; ++level) {
        log_notice("  ");
    }
}

void escape_html_text(char const* text, std::string& result, bool convert_line_breaks) {
    result.clear();
    Utf8Decoder decoder{.cursor = text};
    while (auto const character = decoder.next()) {
        if (character >= 0x80) {
            std::array<char, 0x64> number{};
            std::snprintf(number.data(), number.size(), "&#%d;", static_cast<std::int32_t>(character));
            result.append(number.data());
            continue;
        }
        switch (character) {
        case '\n':
            if (convert_line_breaks) {
                result.append("<br>");
            } else {
                result.push_back('\n');
            }
            break;
        case '\r':
            if (!convert_line_breaks) {
                result.push_back('\r');
            }
            break;
        case '"':
            result.append("&quot;");
            break;
        case '&':
            result.append("&amp;");
            break;
        case '<':
            result.append("&lt;");
            break;
        case '>':
            result.append("&gt;");
            break;
        default:
            result.push_back(static_cast<char>(character));
            break;
        }
    }
}
}
