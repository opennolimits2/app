#include "engine/html_text_element.hpp"

#include "engine/html_element.hpp"
#include "engine/log_function.hpp"

#include <cstdint>
#include <string>

namespace engine {
HTMLTextElement::HTMLTextElement(char const* text) {
    value = text;
}

bool HTMLTextElement::is_text() const {
    return true;
}

bool HTMLTextElement::has_name(char const*) const {
    return false;
}

void HTMLTextElement::dump(std::int32_t depth) {
    write_indentation(depth);
    log_notice("Text: %s\n", value.c_str());
}
}
