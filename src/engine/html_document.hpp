#pragma once

#include "engine/error_object.hpp"
#include "engine/html_element.hpp"
#include "engine/html_parser.hpp"
#include "engine/html_tag_element.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace engine {
struct File;
struct HTMLTagElement;

struct HTMLDocument {
    std::unique_ptr<HTMLTagElement> root;
    bool latin1 = false;

    ErrorObjectReference load(File* file);
    bool parse(File* file);
    void parse_declaration(HTMLParser& parser);
    bool parse_element(HTMLParser& parser, HTMLTagElement* parent);
    HTMLElement* find_body() const;
    bool find_title(std::string& title) const;
    void parse_content(HTMLParser& parser, HTMLTagElement* element, std::string const& name);
    void reset_root();

private:
    static std::string decode_entities(char const* text);
};
}
