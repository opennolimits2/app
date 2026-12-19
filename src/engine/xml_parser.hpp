#pragma once

#include "engine/error_object.hpp"
#include "engine/file_path.hpp"
#include "engine/vector.hpp"
#include "engine/xml.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct File;
struct XMLTagElement;
struct XMLParserBuffer;

struct XMLParser {
    std::vector<std::unique_ptr<XMLParserBuffer>> free_buffers;
    std::vector<XMLParserFunctionName> function_names;
    File* file = nullptr;
    std::int32_t line = 0;
    bool end_of_file = false;
    bool utf8_byte_order_mark = false;
    bool latin1 = false;
    bool unread = false;
    std::int32_t byte_count = 0;
    std::int32_t byte_read_index = 0;
    std::array<char, 0x10000> bytes{};
    std::int32_t unichar_read_index = 0;
    std::array<std::uint32_t, 0x4000> unichars{};

    void read_bytes();
    void parse_byte_order_mark();
    void fill_unichars();
    std::uint32_t decode_character(char first);
    bool parse_white_space(bool required);
    void parse_comment();
    [[noreturn]] void throw_error(char const* message) const;
    [[noreturn]] void throw_unexpected_end_of_file() const;
    [[noreturn]] void throw_unexpected_character(std::uint32_t character) const;
    [[noreturn]] void throw_wrong_end_tag(std::vector<char> const& name, std::string const& expected) const;

    std::uint32_t read_character();
    std::uint32_t read_required_character();
    void unread_character();
    void push_function_name(char const* name);
    void pop_function_name();
    std::unique_ptr<XMLParserBuffer> take_buffer();
    void return_buffer(std::unique_ptr<XMLParserBuffer> buffer);
    void read_keyword(std::uint32_t* keyword, std::size_t count);
    void expect_keyword(std::uint32_t const* keyword, char const* expected) const;
    std::uint32_t read_quote();
    void expect_character(std::uint32_t expected);
    void read_name(XMLParserBuffer& buffer, std::uint32_t first);
    void read_end_tag(XMLTagElement& element, XMLParserBuffer& buffer);
    void parse_markup_declaration(XMLTagElement* parent);
    static bool is_name_character(std::uint32_t character);

private:
    void parse_character_data(XMLTagElement* parent);
    void expect_markup_character(std::uint32_t expected);
};
}
