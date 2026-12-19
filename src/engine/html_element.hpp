#pragma once

#include "engine/error_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct File;
struct HTMLTagElement;

struct HTMLElement {
    virtual ~HTMLElement() = default;
    virtual bool is_text() const = 0;
    virtual bool has_name(char const* candidate) const = 0;
    virtual void dump(std::int32_t depth) = 0;

    std::string value;

    bool is_named(char const* name) const;
    HTMLTagElement* as_tag();

protected:
    static void write_indentation(std::int32_t depth);
};

struct HTMLAttribute {
    std::string name;
    std::string value;
};

using HTMLParserFunctionName = std::array<char, 0x20>;

void escape_html_text(char const* text, std::string& result, bool convert_line_breaks);

}
