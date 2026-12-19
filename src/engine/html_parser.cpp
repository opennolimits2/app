#include "engine/allege.hpp"
#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/html_document.hpp"
#include "engine/html_element.hpp"
#include "engine/html_parse_exception.hpp"
#include "engine/html_parser.hpp"
#include "engine/html_tag_element.hpp"
#include "engine/log_function.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/unicode.hpp"
#include "engine/unicode_character.hpp"
#include "engine/wide_text.hpp"

#include <array>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <memory>
#include <new>
#include <string>
#include <typeinfo>
#include <utility>

namespace engine {

namespace {

constexpr std::size_t LATIN1_ENTITY_COUNT = 0x60;
constexpr std::size_t UTF8_SEQUENCE_LIMIT = 6;

constexpr std::array<char const*, LATIN1_ENTITY_COUNT> LATIN1_ENTITIES = {
    "nbsp",   "iexcl",  "cent",   "pound",  "curren", "yen",    "brvbar", "sect",   "uml",    "copy",   "ordf",   "laquo",
    "not",    "shy",    "reg",    "macr",   "deg",    "plusmn", "sup2",   "sup3",   "acute",  "micro",  "para",   "middot",
    "cedil",  "sup1",   "ordm",   "raquo",  "frac14", "frac12", "frac34", "iquest", "Agrave", "Aacute", "Acirc",  "Atilde",
    "Auml",   "Aring",  "AElig",  "Ccedil", "Egrave", "Eacute", "Ecirc",  "Euml",   "Igrave", "Iacute", "Icirc",  "Iuml",
    "ETH",    "Ntilde", "Ograve", "Oacute", "Ocirc",  "Otilde", "Ouml",   "times",  "Oslash", "Ugrave", "Uacute", "Ucirc",
    "Uuml",   "Yacute", "THORN",  "szlig",  "agrave", "aacute", "acirc",  "atilde", "auml",   "aring",  "aelig",  "ccedil",
    "egrave", "eacute", "ecirc",  "euml",   "igrave", "iacute", "icirc",  "iuml",   "eth",    "ntilde", "ograve", "oacute",
    "ocirc",  "otilde", "ouml",   "divide", "oslash", "ugrave", "uacute", "ucirc",  "uuml",   "yacute", "thorn",  "yuml",
};

constexpr std::array BLOCK_TAGS = {"p", "h1", "h2", "h3", "h4", "h5", "h6", "ul", "ol", "dl", "div", "table"};
constexpr std::array VOID_TAGS = {"link", "meta", "hr", "br", "img"};

bool is_name_character(std::uint32_t character) {
    return is_name_start(character) || character - '0' < 10;
}

void append_character(std::string& text, std::uint32_t character) {
    if (character <= 0x7f) {
        text.push_back(static_cast<char>(character));
        return;
    }
    (UnicodeCharacter{.value = character}).append_utf8(text);
}

ErrorObject* new_html_error(FilePath const& path) {
    auto* error = new HTMLErrorObject;
    error->set_path(path);
    return error;
}

bool matches_any_tag(char const* name, auto const& tags, auto compare) {
    for (auto const* tag : tags) {
        if (compare(name, tag) == 0) {
            return true;
        }
    }
    return false;
}

}

void HTMLParser::read_keyword(std::uint32_t* keyword, std::size_t count) {
    for (std::size_t index = 0; index < count; ++index) {
        keyword[index] = read_character();
        if (end_of_file) {
            throw_unexpected_end_of_file();
        }
    }
    keyword[count] = 0;
}

void HTMLParser::expect_keyword(std::uint32_t const* keyword, char const* expected) const {
    if (compare_unicode_with_ascii(keyword, expected) != 0) {
        throw_error("invalid html decl");
    }
}

std::uint32_t HTMLParser::read_required_character() {
    auto const character = read_character();
    if (end_of_file) {
        throw_unexpected_end_of_file();
    }
    return character;
}

void HTMLParser::expect_character(std::uint32_t expected) {
    if (read_required_character() != expected) {
        throw_error("invalid html decl");
    }
}

std::uint32_t HTMLParser::read_quote() {
    auto const quote = read_required_character();
    if (quote != '"' && quote != '\'') {
        throw_error("invalid html decl");
    }
    return quote;
}

namespace {

void append_entity(std::string& decoded, std::string const& entity) {
    if (entity.size() >= 2 && entity[0] == '#') {
        std::uint32_t value = 0;
        if (entity.size() >= 3 && entity[1] == 'x') {
            for (std::size_t index = 2; index < entity.size(); ++index) {
                auto const digit = static_cast<std::uint32_t>(static_cast<std::uint8_t>(entity[index]));
                if (digit - '0' < 10) {
                    value = (value << 4) + digit - '0';
                } else if (digit - 'a' < 6) {
                    value = (value << 4) + digit - 'a' + 10;
                } else if (digit - 'A' < 6) {
                    value = (value << 4) + digit - 'A' + 10;
                } else {
                    break;
                }
            }
        } else {
            for (std::size_t index = 1; index < entity.size(); ++index) {
                auto const digit = static_cast<std::uint32_t>(static_cast<std::uint8_t>(entity[index]));
                if (digit - '0' >= 10) {
                    break;
                }
                value = value * 10 + digit - '0';
            }
        }
        append_character(decoded, value);
        return;
    }
    if (entity == "lt") {
        decoded.push_back('<');
        return;
    }
    if (entity == "gt") {
        decoded.push_back('>');
        return;
    }
    if (entity == "amp") {
        decoded.push_back('&');
        return;
    }
    if (entity == "quot") {
        decoded.push_back('"');
        return;
    }
    if (entity == "euro") {
        (UnicodeCharacter{.value = 0x20ac}).append_utf8(decoded);
        return;
    }
    if (entity == "trade") {
        (UnicodeCharacter{.value = 0x2122}).append_utf8(decoded);
        return;
    }
    for (std::size_t index = 0; index < LATIN1_ENTITIES.size(); ++index) {
        if (entity == LATIN1_ENTITIES[index]) {
            (UnicodeCharacter{.value = 0xa0 + static_cast<std::uint32_t>(index)}).append_utf8(decoded);
            return;
        }
    }
}

}

std::string HTMLDocument::decode_entities(char const* text) {
    std::string decoded;
    std::string entity;
    bool in_entity = false;
    for (auto const* position = text; *position != 0; ++position) {
        auto const character = *position;
        if (!in_entity) {
            if (character == '&') {
                entity.clear();
                in_entity = true;
            } else {
                decoded.push_back(character);
            }
            continue;
        }
        if (character != ';') {
            entity.push_back(character);
            continue;
        }
        in_entity = false;
        append_entity(decoded, entity);
    }
    return decoded;
}

void HTMLParser::skip_declaration() {
    push_function_name("parseIgnore");
    std::uint32_t character = 0;
    do {
        character = read_required_character();
    } while (character != '>');
    pop_function_name();
}

void HTMLParser::skip_comment() {
    push_function_name("parseComment");
    std::array<std::uint32_t, 4> window{};
    do {
        window[0] = window[1];
        window[1] = window[2];
        window[2] = read_required_character();
    } while (compare_unicode_with_ascii(window.data(), "-->") != 0);
    pop_function_name();
}

void HTMLParser::parse_attributes(HTMLTagElement* element) {
    push_function_name("parseAttributes");
    auto character = read_character();
    if (!end_of_file) {
        std::string attribute_name;
        std::string attribute_value;
        bool in_name = false;
        bool expecting_value = false;
        bool in_value = false;
        auto const add_attribute = [&] {
            element->attributes.emplace_back();
            auto& attribute = element->attributes.back();
            attribute.name.assign(attribute_name.c_str());
            attribute.value.assign(attribute_value.c_str());
        };
        while (true) {
            if (in_name) {
                if (is_name_character(character) || character == ':' || character == '.' || character == '-') {
                    append_character(attribute_name, character);
                } else if (character == '=') {
                    in_name = false;
                    expecting_value = true;
                } else if (character == '>' || character == '/') {
                    unread_character(character);
                    add_attribute();
                    break;
                } else if (character > 0x20) {
                    throw_unexpected_character(character);
                } else {
                    while (true) {
                        auto const next = read_required_character();
                        if (next == '=') {
                            in_name = false;
                            expecting_value = true;
                            break;
                        }
                        if (next < 0x21) {
                            continue;
                        }
                        unread_character(next);
                        add_attribute();
                        in_name = false;
                        break;
                    }
                }
            } else if (expecting_value) {
                if (character == '"') {
                    expecting_value = false;
                    in_value = true;
                } else if (character > 0x20) {
                    throw_unexpected_character(character);
                } else {
                    parse_white_space(false);
                }
            } else if (in_value) {
                if (character == '"') {
                    add_attribute();
                    in_value = false;
                } else {
                    append_character(attribute_value, character);
                }
            } else if (character == '>' || character == '/') {
                unread_character(character);
                break;
            } else if (character <= 0x20) {
                parse_white_space(false);
            } else if (is_name_start(character) || character == ':') {
                attribute_name.clear();
                append_character(attribute_name, character);
                attribute_value.clear();
                in_name = true;
            } else {
                throw_unexpected_character(character);
            }
            character = read_required_character();
        }
    }
    pop_function_name();
}

void HTMLParser::parse_end_tag(std::string const& name) {
    std::string end_name;
    while (true) {
        auto const character = read_required_character();
        if (character == '>') {
            break;
        }
        if (character <= 0x20) {
            parse_white_space(false);
            continue;
        }
        append_character(end_name, character);
    }
    if (end_name == name) {
        if (compare_case_insensitive_utf8(name.c_str(), "p") == 0) {
            in_paragraph = false;
        }
        return;
    }
    if (compare_case_insensitive_utf8(name.c_str(), "p") != 0 || compare_case_insensitive_utf8(end_name.c_str(), "div") != 0) {
        throw_wrong_end_tag(end_name, name);
    }
    log_warning("Implicit </p> in line %d detected\n", line);
    std::wstring wide_name;
    wide_name.reserve(end_name.size());
    assign_wide_from_utf8(wide_name, end_name.c_str());
    for (auto index = wide_name.size(); index > 0; --index) {
        unread_character(static_cast<std::uint32_t>(wide_name[index - 1]));
    }
    unread_character('/');
    unread_character('<');
    in_paragraph = false;
}

std::string HTMLParser::parse_tag_name(std::uint32_t first) {
    push_function_name("parseName");
    std::string name;
    append_character(name, first);
    auto character = read_character();
    while (!end_of_file) {
        if (!is_name_character(character)) {
            unread_character(character);
            break;
        }
        append_character(name, character);
        character = read_character();
    }
    pop_function_name();
    return name;
}

void HTMLDocument::reset_root() {
    root.reset();
}

void HTMLDocument::parse_content(HTMLParser& parser, HTMLTagElement* element, std::string const& name) {
    std::string text;
    while (true) {
        auto character = parser.read_required_character();
        if (character == '\r') {
            continue;
        }
        if (character != '<') {
            append_character(text, character);
            continue;
        }
        if (!text.empty()) {
            element->add_text(decode_entities(text.c_str()).c_str());
            text.clear();
        }
        character = parser.read_required_character();
        if (character == '/') {
            parser.parse_end_tag( name);
            return;
        }
        parser.unread_character(character);
        if (!parse_element(parser, element)) {
            parser.unread_character('<');
            return;
        }
    }
}

HTMLParseException::HTMLParseException(HTMLParser const& parser, char const* format, ...) {
    std::array<char, 0x100> text{};
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(text.data(), text.size(), format, arguments);
    va_end(arguments);
    auto const* function = parser.function_names.empty() ? "(none)" : parser.function_names.back().data();
    std::snprintf(message.data(), message.size(), "HTMLParseException in line %d: \"%s\" in function: %s", parser.line, text.data(), function);
}

char const* HTMLParseException::what() const noexcept {
    return message.data();
}

void HTMLParser::push_function_name(char const* name) {
    HTMLParserFunctionName entry;
    copy_bounded(entry.data(), name, static_cast<std::int32_t>(entry.size()));
    function_names.push_back(entry);
}

void HTMLParser::pop_function_name() {
    if (!function_names.empty()) {
        function_names.pop_back();
    }
}

void HTMLParser::throw_error(char const* text) const {
    throw HTMLParseException(*this, "%s", text);
}

void HTMLParser::throw_unexpected_end_of_file() const {
    auto const path = file->path_text();
    throw HTMLParseException(*this, "unexpected end of file in %s", path.c_str());
}

void HTMLParser::throw_unexpected_character(std::uint32_t character) const {
    auto const path = file->path_text();
    throw HTMLParseException(*this, "%s: unexpected character 0x%X in line %d", path.c_str(), character, line);
}

void HTMLParser::throw_wrong_end_tag(std::string const& found, std::string const& expected) const {
    auto const path = file->path_text();
    throw HTMLParseException(*this, "wrong end tag '%s' (expected '%s') in %s in line %d", found.c_str(), expected.c_str(), path.c_str(), line);
}

void HTMLParser::parse_byte_order_mark() {
    auto const first = file->read_character();
    if (first == 0xef) {
        if (file->read_character() == 0xbb && file->read_character() == 0xbf) {
            utf8_byte_order_mark = true;
            return;
        }
        throw_error("invalid byte order mark");
    }
    if (first == 0xfe || first == 0xff) {
        auto const expected_second = first == 0xfe ? 0xff : 0xfe;
        if (file->read_character() == expected_second) {
            throw_error("utf-16 not supported");
        }
        throw_error("invalid byte order mark");
    }
    file->unread_character();
}

std::uint32_t HTMLParser::read_character() {
    if (!unread_characters.empty()) {
        auto const pending = unread_characters.back();
        unread_characters.pop_back();
        if (pending == '\n') {
            ++line;
        }
        return pending;
    }
    if (end_of_file) {
        return 0;
    }
    std::uint32_t character = 0;
    if (latin1) {
        auto const byte = file->read_character();
        if (byte == -1) {
            end_of_file = true;
            return 0;
        }
        character = latin1_to_unicode(static_cast<char>(byte));
    } else {
        std::array<char, UTF8_SEQUENCE_LIMIT> bytes{};
        std::int32_t required = 0;
        std::int32_t consumed = 0;
        auto const first = file->read_character();
        if (first == -1) {
            end_of_file = true;
        } else {
            bytes[0] = static_cast<char>(first);
            character = decode_utf8(bytes.data(), 1, &consumed, &required);
            for (std::int32_t count = 2; consumed == 0 && count <= static_cast<std::int32_t>(UTF8_SEQUENCE_LIMIT); ++count) {
                auto const next = file->read_character();
                if (next == -1) {
                    end_of_file = true;
                    break;
                }
                bytes[static_cast<std::size_t>(count - 1)] = static_cast<char>(next);
                character = decode_utf8(bytes.data(), count, &consumed, &required);
            }
        }
        if (required >= 1 && !end_of_file) {
            character = '?';
        }
    }
    if (end_of_file) {
        return character;
    }
    if (character == '\n') {
        ++line;
    }
    return character;
}

void HTMLParser::unread_character(std::uint32_t character) {
    ASSERT(!end_of_file);
    unread_characters.push_back(character);
    if (character == '\n') {
        --line;
    }
}

bool HTMLParser::parse_white_space(bool required) {
    push_function_name("parseWhiteSpace");
    auto character = read_character();
    if (end_of_file) {
        if (required) {
            throw_unexpected_end_of_file();
        }
        pop_function_name();
        return false;
    }
    if (character > 0x20) {
        if (required) {
            throw_unexpected_character(character);
        }
        unread_character(character);
        pop_function_name();
        return false;
    }
    while (true) {
        character = read_character();
        if (end_of_file) {
            break;
        }
        if (character >= 0x21) {
            unread_character(character);
            break;
        }
    }
    pop_function_name();
    return true;
}

HTMLElement* HTMLDocument::find_body() const {
    if (root == nullptr) {
        return nullptr;
    }
    for (auto const& child : root->children) {
        if (child->is_text()) {
            continue;
        }
        if (compare_case_insensitive_utf8(child->value.c_str(), "body") == 0) {
            return child.get();
        }
    }
    return nullptr;
}

bool HTMLDocument::find_title(std::string& title) const {
    if (root == nullptr) {
        return false;
    }
    auto const* head = static_cast<HTMLTagElement const*>(nullptr);
    for (auto const& child : root->children) {
        if (child->is_text()) {
            continue;
        }
        if (compare_case_insensitive_utf8(child->value.c_str(), "head") == 0) {
            head = static_cast<HTMLTagElement const*>(child.get());
            break;
        }
    }
    if (head == nullptr) {
        return false;
    }
    for (auto const& child : head->children) {
        if (child->is_text()) {
            continue;
        }
        if (compare_case_insensitive_utf8(child->value.c_str(), "title") != 0) {
            continue;
        }
        title.clear();
        for (auto const& text : static_cast<HTMLTagElement const*>(child.get())->children) {
            if (text->is_text()) {
                title = text->value;
                break;
            }
        }
        return true;
    }
    return false;
}

ErrorObjectReference HTMLDocument::load(File* file) {
    if (file == nullptr) {
        auto* error = new HTMLErrorObject;
        FilePath empty_path;
        error->set_path(empty_path);
        error->format_error_message("%s", "Cannot open HTML-File: null file");
        return ErrorObjectReference(error);
    }
    if (!file->open_for_reading()) {
        auto const& path = file->path();
        auto const* last_error = System::take_last_error().c_str();
        auto* error = new_html_error(path);
        if (last_error != nullptr && *last_error != 0) {
            error->format_error_message("%s (%s)", "Cannot open HTML-File", last_error);
        } else {
            error->format_error_message("%s", "Cannot open HTML-File");
        }
        return ErrorObjectReference(error);
    }
    reset_root();
    latin1 = false;
    ErrorObjectReference result;
    if (!parse(file)) {
        reset_root();
        latin1 = false;
        auto* error = new_html_error(file->path());
        error->format_error_message("%s", "Cannot read HTML-File");
        result = ErrorObjectReference(error);
    }
    file->close();
    return result;
}

bool HTMLDocument::parse(File* file) {
    HTMLParser parser{.file = file};
    try {
        parser.push_function_name("parseTopLevel");
        parser.parse_byte_order_mark();
        bool seen_declaration = false;
        while (true) {
            auto const character = parser.read_character();
            if (parser.end_of_file) {
                break;
            }
            if (character > '<') {
                parser.throw_unexpected_character(character);
            }
            if (is_white_space(character)) {
                continue;
            }
            if (character != '<') {
                parser.throw_unexpected_character(character);
            }
            auto const next = parser.read_character();
            if (next == '?') {
                if (seen_declaration) {
                    parser.throw_error("two html decl found");
                }
                parse_declaration(parser);
                seen_declaration = true;
            } else {
                parser.unread_character(next);
                parse_element(parser, nullptr);
            }
            if (parser.end_of_file) {
                break;
            }
        }
    } catch (std::exception const& exception) {
        auto const* text = exception.what();
        if (text != nullptr) {
            log_leveled(LogLevel::warning, "%s\n", text);
        }
        return false;
    }
    return true;
}

void HTMLDocument::parse_declaration(HTMLParser& parser) {
    parser.push_function_name("parseHTMLDecl");
    std::array<std::uint32_t, 12> keyword{};
    parser.read_keyword( keyword.data(), 3);
    parser.expect_keyword( keyword.data(), "html");
    parser.parse_white_space(true);
    parser.read_keyword( keyword.data(), 7);
    parser.expect_keyword( keyword.data(), "version");
    parser.parse_white_space(false);
    parser.expect_character( '=');
    parser.parse_white_space(false);
    auto const quote = parser.read_quote();
    parser.read_keyword( keyword.data(), 4);
    if (keyword[3] != quote) {
        parser.throw_error("unsupported html version");
    }
    keyword[3] = 0;
    if (compare_unicode_with_ascii(keyword.data(), "1.0") != 0) {
        parser.throw_error("unsupported html version");
    }
    auto const separated = parser.parse_white_space(false);
    auto character = parser.read_required_character();
    if (separated && character == 'e') {
        keyword[0] = 'e';
        parser.read_keyword( keyword.data() + 1, 7);
        parser.expect_keyword( keyword.data(), "encoding");
        parser.parse_white_space(false);
        parser.expect_character( '=');
        parser.parse_white_space(false);
        auto const encoding_quote = parser.read_quote();
        std::string encoding;
        while (true) {
            auto const encoding_character = parser.read_required_character();
            if (encoding_character == encoding_quote) {
                break;
            }
            append_character(encoding, encoding_character);
        }
        if (compare_case_insensitive_utf8(encoding.c_str(), "UTF-8") == 0) {
            parser.latin1 = false;
        } else {
            if (compare_case_insensitive_utf8(encoding.c_str(), "ISO-8859-1") != 0) {
                parser.throw_error("unsupported html encoding");
            }
            if (parser.utf8_byte_order_mark) {
                parser.throw_error("unexpected encoding found");
            }
            parser.latin1 = true;
        }
        parser.parse_white_space(false);
        character = parser.read_required_character();
    }
    if (character != '?') {
        parser.throw_error("invalid html decl");
    }
    parser.expect_character( '>');
    parser.pop_function_name();
}

bool HTMLDocument::parse_element(HTMLParser& parser, HTMLTagElement* parent) {
    parser.push_function_name("parseElement");
    auto character = parser.read_required_character();
    if (character == '!') {
        auto const second = parser.read_required_character();
        if (second == '-' && parser.read_required_character() == '-') {
            parser.skip_comment();
        } else {
            parser.skip_declaration();
        }
        parser.pop_function_name();
        return true;
    }
    if (!is_name_start(character)) {
        parser.throw_unexpected_character(character);
    }
    auto const name = parser.parse_tag_name( character);
    if (parser.in_paragraph && matches_any_tag(name.c_str(), BLOCK_TAGS, compare_case_insensitive_utf8)) {
        if (parent == nullptr || compare_case_insensitive_utf8(parent->value.c_str(), "p") != 0) {
            parser.throw_error("invalid use of p-tag");
        }
        log_warning("Implicit </p> in line %d detected\n", parser.line);
        parser.in_paragraph = false;
        for (auto index = name.size(); index > 0; --index) {
            parser.unread_character(static_cast<std::uint32_t>(static_cast<std::int32_t>(name[index - 1])));
        }
        parser.pop_function_name();
        return false;
    }
    if (name.size() == 1 && (name[0] == 'p' || name[0] == 'P')) {
        parser.in_paragraph = true;
    }
    auto created = std::make_unique<HTMLTagElement>();
    auto* const element = created.get();
    if (parent != nullptr) {
        parent->add_child(std::move(created));
    } else {
        if (compare_case_insensitive_utf8(name.c_str(), "html") != 0) {
            parser.throw_error("unknown top level tag");
        }
        if (root != nullptr) {
            parser.throw_error("more than one html top level tag");
        }
        root = std::move(created);
    }
    element->value.assign(name);
    parser.parse_white_space(false);
    parser.parse_attributes( element);
    character = parser.read_character();
    if (parser.end_of_file) {
        parser.throw_error("incomplete file");
    }
    if (character == '>') {
        if (!matches_any_tag(name.c_str(), VOID_TAGS, compare_case_insensitive)) {
            parse_content(parser, element, name);
        }
    } else if (character == '/') {
        character = parser.read_character();
        if (parser.end_of_file) {
            parser.throw_error("incomplete file");
        }
        if (character != '>') {
            parser.throw_unexpected_character(character);
        }
    } else {
        parser.throw_unexpected_character(character);
    }
    parser.pop_function_name();
    return true;
}

}
