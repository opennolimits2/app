#pragma once

#include "engine/error_object.hpp"
#include "engine/html_element.hpp"
#include "engine/html_tag_element.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct File;
struct HTMLTagElement;

struct HTMLParser {
    std::vector<HTMLParserFunctionName> function_names;
    File* file = nullptr;
    std::vector<std::uint32_t> unread_characters;
    std::int32_t line = 1;
    bool end_of_file = false;
    bool utf8_byte_order_mark = false;
    bool latin1 = true;
    bool in_paragraph = false;

    void parse_byte_order_mark();
    std::uint32_t read_character();
    void unread_character(std::uint32_t character);
    bool parse_white_space(bool required);
    void push_function_name(char const* name);
    void pop_function_name();
    [[noreturn]] void throw_error(char const* text) const;
    [[noreturn]] void throw_unexpected_end_of_file() const;
    [[noreturn]] void throw_unexpected_character(std::uint32_t character) const;
    [[noreturn]] void throw_wrong_end_tag(std::string const& found, std::string const& expected) const;
    void read_keyword(std::uint32_t* keyword, std::size_t count);
    void expect_keyword(std::uint32_t const* keyword, char const* expected) const;
    std::uint32_t read_required_character();
    void expect_character(std::uint32_t expected);
    std::uint32_t read_quote();
    void parse_attributes(HTMLTagElement* element);
    void parse_end_tag(std::string const& name);
    std::string parse_tag_name(std::uint32_t first);
    void skip_declaration();
    void skip_comment();
};
}
