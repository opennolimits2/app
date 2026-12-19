#pragma once

#include "engine/error_object.hpp"
#include "engine/file_path.hpp"
#include "engine/vector.hpp"
#include "engine/xml_element.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <utility>

namespace engine {
struct XMLTextElement;

struct XMLTextElement : XMLElement {
    XMLTextElement(std::string const& text) : text(text) {
    }

    XMLTextElement(std::string&& text) : text(std::move(text)) {
    }

    XMLTextElement(char const* characters, std::size_t count) : text(characters, count) {
    }

    std::string text;

    static std::unique_ptr<XMLTextElement> create_copied(std::string const& text);
    static std::unique_ptr<XMLTextElement> create_moved(std::string& text);

    void print(std::size_t depth) const override;
    XMLTextElement* as_text_element() const override;
};
}
