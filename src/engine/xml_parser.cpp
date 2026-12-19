#include "engine/xml_parser.hpp"

#include "engine/allege.hpp"
#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/string_tools.hpp"
#include "engine/unicode.hpp"
#include "engine/unicode_character.hpp"
#include "engine/xml.hpp"
#include "engine/xml_parse_exception.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace engine {

namespace {

constexpr std::int32_t UNICHAR_CAPACITY = 0x4000;
constexpr std::int32_t BYTE_CAPACITY = 0x10000;
constexpr std::array<std::uint8_t, 3> UTF8_BYTE_ORDER_MARK = {0xef, 0xbb, 0xbf};
constexpr std::array<std::uint8_t, 2> UTF16_BIG_ENDIAN_BYTE_ORDER_MARK = {0xfe, 0xff};
constexpr std::array<std::uint8_t, 2> UTF16_LITTLE_ENDIAN_BYTE_ORDER_MARK = {0xff, 0xfe};

}

bool XMLParser::is_name_character(std::uint32_t character) {
    return is_name_start(character) || (character >= '0' && character <= '9') || character == ':';
}

void XMLParser::read_keyword(std::uint32_t* keyword, std::size_t count) {
    for (std::size_t index = 0; index < count; ++index) {
        keyword[index] = read_required_character();
    }
    keyword[count] = 0;
}

void XMLParser::expect_keyword(std::uint32_t const* keyword, char const* expected) const {
    if (compare_unicode_with_ascii(keyword, expected) != 0) {
        throw_error("invalid xmldecl");
    }
}

std::uint32_t XMLParser::read_quote() {
    auto const quote = read_required_character();
    if (quote != '"' && quote != '\'') {
        throw_error("invalid xmldecl");
    }
    return quote;
}

void XMLParser::expect_character(std::uint32_t expected) {
    if (read_required_character() != expected) {
        throw_error("invalid xmldecl");
    }
}

void XMLParser::read_end_tag(XMLTagElement& element, XMLParserBuffer& buffer) {
    auto& characters = buffer.characters;
    characters.clear();
    characters.reserve(element.name.size());
    while (true) {
        auto const character = read_required_character();
        if (character == '\n' || character == '\t' || character == '\r' || character == ' ') {
            parse_white_space(false);
            continue;
        }
        if (character == '>') {
            break;
        }
        UnicodeCharacter{.value = character}.append_xml_character(characters);
    }
    if (characters.size() != element.name.size() || std::memcmp(characters.data(), element.name.data(), characters.size()) != 0) {
        throw_wrong_end_tag(characters, element.name);
    }
}

void XMLParser::parse_character_data(XMLTagElement* parent) {
    push_function_name("parseCDATA");
    std::string text;
    std::array<std::uint32_t, 4> window{};
    while (true) {
        window[1] = window[2];
        window[2] = read_required_character();
        if (compare_unicode_with_ascii(window.data(), "]]>") == 0) {
            break;
        }
        if (window[2] < 0x80) {
            text.push_back(static_cast<char>(window[2]));
        } else {
            (UnicodeCharacter{.value = window[2]}).append_utf8(text);
        }
        window[0] = window[1];
    }
    if (text.size() > 1) {
        text.resize(text.size() - 2, 0);
        if (parent != nullptr) {
            parent->add_cdata(text);
        }
    }
    pop_function_name();
}

void XMLParser::expect_markup_character(std::uint32_t expected) {
    auto const character = read_required_character();
    if (character != expected) {
        throw_unexpected_character(character);
    }
}

void XMLParser::parse_markup_declaration(XMLTagElement* parent) {
    auto const character = read_required_character();
    if (character == '[') {
        for (auto const expected : {'C', 'D', 'A', 'T', 'A', '['}) {
            expect_markup_character(static_cast<std::uint32_t>(expected));
        }
        parse_character_data(parent);
        return;
    }
    if (character != '-') {
        throw_unexpected_character(character);
    }
    expect_markup_character('-');
    parse_comment();
}

void XMLParser::read_name(XMLParserBuffer& buffer, std::uint32_t first) {
    push_function_name("parseName");
    UnicodeCharacter{.value = first}.append_xml_character(buffer.characters);
    auto character = read_character();
    while (character != 0 && !end_of_file) {
        if (!is_name_character(character)) {
            unread_character();
            break;
        }
        UnicodeCharacter{.value = character}.append_xml_character(buffer.characters);
        character = read_character();
    }
    pop_function_name();
}

void XMLParser::read_bytes() {
    byte_read_index = 0;
    if (file->end_of_file()) {
        byte_count = 0;
        return;
    }
    if (file->has_error()) {
        byte_count = 0;
        return;
    }
    byte_count = static_cast<std::int32_t>(file->read(bytes.data(), 1, BYTE_CAPACITY));
}

void XMLParser::parse_byte_order_mark() {
    auto const read_byte = [&](std::uint8_t& value) {
        if (byte_read_index == byte_count) {
            read_bytes();
            if (byte_count == 0) {
                return false;
            }
        }
        value = static_cast<std::uint8_t>(bytes[byte_read_index++]);
        return true;
    };
    std::uint8_t first = 0;
    if (!read_byte(first)) {
        if (byte_read_index - 1 >= 0) {
            --byte_read_index;
        }
        return;
    }
    std::uint8_t second = 0;
    if (first == UTF8_BYTE_ORDER_MARK[0]) {
        if (!read_byte(second) || second != UTF8_BYTE_ORDER_MARK[1]) {
            throw_error("invalid byte order mark");
        }
        std::uint8_t third = 0;
        if (!read_byte(third) || third != UTF8_BYTE_ORDER_MARK[2]) {
            throw_error("invalid byte order mark");
        }
        utf8_byte_order_mark = true;
        return;
    }
    if (first == UTF16_BIG_ENDIAN_BYTE_ORDER_MARK[0]) {
        if (read_byte(second) && second == UTF16_BIG_ENDIAN_BYTE_ORDER_MARK[1]) {
            throw_error("utf-16 not supported");
        }
        throw_error("invalid byte order mark");
    }
    if (first == UTF16_LITTLE_ENDIAN_BYTE_ORDER_MARK[0]) {
        if (read_byte(second) && second == UTF16_LITTLE_ENDIAN_BYTE_ORDER_MARK[1]) {
            throw_error("utf-16 not supported");
        }
        throw_error("invalid byte order mark");
    }
    if (byte_read_index - 1 >= 0) {
        --byte_read_index;
    }
}

void XMLParser::fill_unichars() {
    if (!end_of_file) {
        for (std::int32_t index = 0; index < UNICHAR_CAPACITY; ++index) {
            if (byte_read_index == byte_count) {
                read_bytes();
                if (byte_count == 0) {
                    std::memset(&unichars[static_cast<std::size_t>(index)], 0, static_cast<std::size_t>(BYTE_CAPACITY - index * 4));
                    break;
                }
            }
            auto const byte = bytes[static_cast<std::size_t>(byte_read_index++)];
            if (static_cast<std::int8_t>(byte) >= 0) {
                unichars[static_cast<std::size_t>(index)] = static_cast<std::uint8_t>(byte);
                continue;
            }
            unichars[static_cast<std::size_t>(index)] = decode_character(byte);
        }
    }
    unichar_read_index = 0;
}

std::uint32_t XMLParser::decode_character(char first) {
    if (latin1) {
        return latin1_to_unicode(first);
    }
    std::array<char, 6> sequence{};
    sequence[0] = first;
    std::int32_t consumed = 0;
    std::uint32_t value = 0;
    for (std::int32_t count = 2; count <= 6; ++count) {
        if (byte_read_index == byte_count) {
            read_bytes();
            if (byte_count == 0) {
                end_of_file = true;
                return 0;
            }
        }
        sequence[static_cast<std::size_t>(count - 1)] = bytes[static_cast<std::size_t>(byte_read_index++)];
        value = decode_utf8(sequence.data(), count, &consumed, nullptr);
        if (consumed != 0) {
            return value;
        }
    }
    return '?';
}

std::uint32_t XMLParser::read_character() {
    unread = false;
    if (unichar_read_index == UNICHAR_CAPACITY) {
        fill_unichars();
    }
    auto const character = unichars[static_cast<std::size_t>(unichar_read_index)];
    if (character == 0) {
        end_of_file = true;
        return 0;
    }
    ++unichar_read_index;
    if (character == '\n') {
        ++line;
    }
    return character;
}

std::uint32_t XMLParser::read_required_character() {
    auto const character = read_character();
    if (character == 0) {
        throw_unexpected_end_of_file();
    }
    return character;
}

void XMLParser::unread_character() {
    ASSERT(!end_of_file && !unread);
    ASSERT(unichar_read_index - 1 >= 0);
    --unichar_read_index;
    unread = true;
    if (unichars[static_cast<std::size_t>(unichar_read_index)] == '\n') {
        --line;
    }
}

void XMLParser::push_function_name(char const* name) {
    function_names.push_back({.name = name});
}

void XMLParser::pop_function_name() {
    ASSERT(!function_names.empty());
    function_names.pop_back();
}

std::unique_ptr<XMLParserBuffer> XMLParser::take_buffer() {
    if (free_buffers.empty()) {
        return std::make_unique<XMLParserBuffer>();
    }
    auto buffer = std::move(free_buffers.back());
    free_buffers.pop_back();
    buffer->characters.clear();
    return buffer;
}

void XMLParser::return_buffer(std::unique_ptr<XMLParserBuffer> buffer) {
    free_buffers.push_back(std::move(buffer));
}

bool XMLParser::parse_white_space(bool required) {
    push_function_name("parseWhiteSpace");
    auto character = read_character();
    if (character == 0 || end_of_file) {
        if (required) {
            throw_unexpected_end_of_file();
        }
        pop_function_name();
        return false;
    }
    if (!is_white_space(character)) {
        if (required) {
            throw_unexpected_character(character);
        }
        unread_character();
        pop_function_name();
        return false;
    }
    while (true) {
        character = read_character();
        if (character == 0 || end_of_file) {
            pop_function_name();
            return true;
        }
        if (!is_white_space(character)) {
            break;
        }
    }
    unread_character();
    pop_function_name();
    return true;
}

void XMLParser::parse_comment() {
    push_function_name("parseComment");
    std::array<std::uint32_t, 4> window{};
    do {
        window[0] = window[1];
        window[1] = window[2];
        window[2] = read_required_character();
    } while (compare_unicode_with_ascii(window.data(), "-->") != 0);
    pop_function_name();
}

void XMLParser::throw_error(char const* message) const {
    throw XMLParseException(*this, "%s", message);
}

void XMLParser::throw_unexpected_end_of_file() const {
    auto const path = file->path_text();
    throw XMLParseException(*this, "%s: unexpected end of file", path.c_str());
}

void XMLParser::throw_unexpected_character(std::uint32_t character) const {
    auto const path = file->path_text();
    throw XMLParseException(*this, "%s: unexpected character 0x%X in line %d", path.c_str(), character, line);
}

void XMLParser::throw_wrong_end_tag(std::vector<char> const& name, std::string const& expected) const {
    auto text = file->path_text();
    text.append(": wrong end tag '");
    text.append(name.data(), name.size());
    text.append("' (expected: '");
    text.append(expected);
    text.append("') in line ");
    text.append(std::to_string(line));
    throw_error(text.c_str());
}

void XMLDocument::parse(File* file) {
    XMLParser parser_object{.file = file, .line = 1, .unichar_read_index = UNICHAR_CAPACITY};
    auto* const parser = &parser_object;
    parser->push_function_name("parseTopLevel");
    parser->parse_byte_order_mark();
    auto seen_declaration = false;
    while (true) {
        auto const character = parser->read_character();
        if (parser->end_of_file) {
            break;
        }
        if (character > '<') {
            parser->throw_unexpected_character(character);
        }
        if (is_white_space(character)) {
            continue;
        }
        if (character != '<') {
            parser->throw_unexpected_character(character);
        }
        if (parser->read_required_character() == '?') {
            if (seen_declaration) {
                parser->throw_error("two xmldecl found");
            }
            parse_declaration(*parser);
            seen_declaration = true;
        } else {
            parser->unread_character();
            parse_element(*parser, nullptr);
        }
        if (parser->end_of_file) {
            break;
        }
    }
    if (root == nullptr) {
        parser->throw_error("incomplete file");
    }
}

}
