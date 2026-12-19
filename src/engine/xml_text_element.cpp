#include "engine/xml_text_element.hpp"

#include <memory>
#include <string>
#include <utility>

namespace engine {
std::unique_ptr<XMLTextElement> XMLTextElement::create_copied(std::string const& text) {
    return std::make_unique<XMLTextElement>(text);
}

std::unique_ptr<XMLTextElement> XMLTextElement::create_moved(std::string& text) {
    return std::make_unique<XMLTextElement>(std::move(text));
}

XMLTextElement* XMLTextElement::as_text_element() const {
    return const_cast<XMLTextElement*>(this);
}
}
