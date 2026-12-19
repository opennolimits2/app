#include "engine/xml.hpp"

#include "engine/allege.hpp"
#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/unicode.hpp"
#include "engine/unicode_character.hpp"
#include "engine/utf8_decoder.hpp"
#include "engine/utf8_encoding.hpp"
#include "engine/xml_element.hpp"
#include "engine/xml_parser.hpp"
#include "engine/xml_text_element.hpp"
#include "engine/xmlc_data_element.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
XMLTagElement* XMLDocument::create_root(char const* name) {
    if (root != nullptr) {
        return root.get();
    }
    root = XMLTagElement::create_named(name);
    return root.get();
}

void XMLDocument::format(char const* indentation) {
    if (root == nullptr) {
        return;
    }
    root->format(indentation, 0);
}

void XMLDocument::push_decoded(std::string& text, std::uint32_t value) {
    UnicodeCharacter const character{.value = value & 0xffff};
    if (character.value < 0x80) {
        text.push_back(static_cast<char>(value));
        return;
    }
    character.append_utf8(text);
}

void XMLDocument::decode_numeric_entity(std::string& text, char const* entity, std::size_t length) {
    auto digit = static_cast<std::uint32_t>(static_cast<std::uint8_t>(entity[1]));
    if (digit < '0' || digit > '9') {
        return;
    }
    std::uint32_t value = 0;
    std::size_t index = 2;
    std::size_t position = 2;
    while (true) {
        position = index;
        value = value + digit - '0';
        if (length == index) {
            break;
        }
        value *= 10;
        digit = static_cast<std::uint8_t>(entity[position]);
        index = position + 1;
        if (digit < '0' || digit > '9') {
            break;
        }
    }
    if (position < length) {
        return;
    }
    push_decoded(text, value);
}

void XMLDocument::decode_hexadecimal_entity(std::string& text, char const* entity, std::size_t length) {
    std::uint32_t value = 0;
    auto const* digits = entity + 2;
    for (auto remaining = length - 2; remaining != 0; --remaining) {
        auto const digit = static_cast<std::uint32_t>(static_cast<std::uint8_t>(*digits));
        std::uint32_t nibble = 0;
        if (digit >= '0' && digit <= '9') {
            nibble = digit - '0';
        } else if (digit >= 'a' && digit <= 'f') {
            nibble = digit - 'a' + 10;
        } else if (digit >= 'A' && digit <= 'F') {
            nibble = digit - 'A' + 10;
        } else {
            return;
        }
        value = (value << 4) + nibble;
        ++digits;
    }
    push_decoded(text, value);
}

void XMLDocument::decode_hash_entity(std::string& text, char const* entity, std::size_t length) {
    if (entity[0] != '#') {
        return;
    }
    if (entity[1] != 'x') {
        decode_numeric_entity(text, entity, length);
        return;
    }
    decode_hexadecimal_entity(text, entity, length);
}

void XMLDocument::decode_entity(std::string& text, char const* entity, std::size_t length) {
    if (length == 2) {
        if (entity[0] == 'l') {
            if (entity[1] == 't') {
                text.push_back('<');
            }
            return;
        }
        if (entity[0] == 'g') {
            if (entity[1] == 't') {
                text.push_back('>');
            }
            return;
        }
        if (entity[0] == '#') {
            decode_numeric_entity(text, entity, length);
        }
        return;
    }
    if (length == 4) {
        if (entity[0] == 'q') {
            if (entity[1] == 'u' && entity[2] == 'o' && entity[3] == 't') {
                text.push_back('"');
            }
            return;
        }
        if (entity[0] == 'a') {
            if (entity[1] == 'p' && entity[2] == 'o' && entity[3] == 's') {
                text.push_back('\'');
            }
            return;
        }
        decode_hash_entity(text, entity, length);
        return;
    }
    if (length == 3) {
        if (entity[0] == 'a') {
            if (entity[1] == 'm' && entity[2] == 'p') {
                text.push_back('&');
            }
            return;
        }
        decode_hash_entity(text, entity, length);
        return;
    }
    if (length < 3) {
        return;
    }
    decode_hash_entity(text, entity, length);
}

std::string XMLDocument::decode_entities(std::vector<char> const& characters) {
    std::string text;
    text.reserve(characters.size());
    text.clear();
    char const* entity = nullptr;
    std::size_t length = 0;
    auto const* position = characters.data();
    auto const* end = characters.data() + characters.size();
    if (end - position < 1) {
        return text;
    }
    while (position < end) {
        auto const character = *position;
        ++position;
        if (entity == nullptr) {
            if (character == '&') {
                length = 0;
                entity = position;
                continue;
            }
            text.push_back(character);
            continue;
        }
        if (character != ';') {
            ++length;
            continue;
        }
        decode_entity(text, entity, length);
        length = 0;
        entity = nullptr;
    }
    return text;
}

void XMLDocument::flush_text(XMLTagElement& element, XMLParserBuffer& buffer, bool& has_entity) {
    auto& characters = buffer.characters;
    if (characters.empty()) {
        return;
    }
    if (!has_entity) {
        element.add_text_range(characters.data(), characters.size());
        has_entity = false;
        characters.clear();
        return;
    }
    auto text = decode_entities(characters);
    element.add_child(XMLTextElement::create_moved(text));
    characters.clear();
    has_entity = false;
}

void XMLDocument::reset_document() {
    root.reset();
    latin1 = false;
    standalone = false;
}

void XMLDocument::parse_declaration(XMLParser& parser) {
    parser.push_function_name("parseXMLDecl");
    std::array<std::uint32_t, 12> keyword{};
    parser.read_keyword(keyword.data(), 3);
    parser.expect_keyword(keyword.data(), "xml");
    parser.parse_white_space(true);
    parser.read_keyword(keyword.data(), 7);
    parser.expect_keyword(keyword.data(), "version");
    parser.parse_white_space(false);
    parser.expect_character('=');
    parser.parse_white_space(false);
    auto quote = parser.read_quote();
    parser.read_keyword(keyword.data(), 4);
    if (keyword[3] != quote) {
        parser.throw_error("unsupported xml version");
    }
    keyword[3] = 0;
    if (compare_unicode_with_ascii(keyword.data(), "1.0") != 0) {
        parser.throw_error("unsupported xml version");
    }
    auto white_space = parser.parse_white_space(false);
    auto character = parser.read_required_character();
    if (character == '\n') {
        parser.throw_error("invalid xmldecl");
    }
    if (white_space && character == 'e') {
        keyword[0] = 'e';
        parser.read_keyword(keyword.data() + 1, 7);
        parser.expect_keyword(keyword.data(), "encoding");
        parser.parse_white_space(false);
        parser.expect_character('=');
        parser.parse_white_space(false);
        quote = parser.read_quote();
        std::string encoding;
        while (true) {
            auto const encoded = parser.read_required_character();
            if (encoded == quote) {
                break;
            }
            if (encoded < 0x80) {
                encoding.push_back(static_cast<char>(encoded));
                continue;
            }
            (UnicodeCharacter{.value = encoded}).append_utf8(encoding);
        }
        auto use_latin1 = false;
        if (compare_case_insensitive(encoding.c_str(), "UTF-8") != 0) {
            if (compare_case_insensitive(encoding.c_str(), "ISO-8859-1") != 0) {
                parser.throw_error("unsupported xml encoding");
            }
            if (parser.utf8_byte_order_mark) {
                parser.throw_error("unexpected encoding found");
            }
            use_latin1 = true;
        }
        parser.latin1 = use_latin1;
        white_space = parser.parse_white_space(false);
        character = parser.read_required_character();
    }
    if (white_space && character == 's') {
        keyword[0] = 's';
        parser.read_keyword(keyword.data() + 1, 9);
        parser.expect_keyword(keyword.data(), "standalone");
        parser.parse_white_space(false);
        parser.expect_character('=');
        quote = parser.read_quote();
        auto const first = parser.read_required_character();
        auto const second = parser.read_required_character();
        auto const third = parser.read_required_character();
        if (first == 'n' && second == 'o' && third == quote) {
            standalone = false;
        } else {
            auto const fourth = parser.read_required_character();
            if (first != 'y' || second != 'e' || third != 's' || fourth != quote) {
                parser.throw_error("invalid xmldecl");
            }
            standalone = true;
        }
        parser.parse_white_space(false);
        character = parser.read_required_character();
    }
    if (character != '?') {
        parser.throw_error("invalid xmldecl");
    }
    parser.expect_character('>');
    parser.pop_function_name();
}

void XMLDocument::parse_attributes(XMLParser& parser, XMLTagElement* element) const {
    auto name = parser.take_buffer();
    auto value = parser.take_buffer();
    parser.push_function_name("parseAttributes");
    auto character = parser.read_character();
    if (character == 0 || parser.end_of_file) {
        parser.pop_function_name();
        parser.return_buffer(std::move(value));
        parser.return_buffer(std::move(name));
        return;
    }
    auto in_name = false;
    auto after_name = false;
    auto in_value = false;
    auto single_quoted = false;
    auto const add_attribute = [&] {
        element->attributes.emplace_back();
        auto& attribute = element->attributes.back();
        attribute.name.assign(name->characters.data(), name->characters.size());
        attribute.value.assign(value->characters.data(), value->characters.size());
    };
    while (true) {
        if (in_name) {
            if (XMLParser::is_name_character(character)) {
                UnicodeCharacter{.value = character}.append_xml_character(name->characters);
            } else if (character > '=') {
                parser.throw_unexpected_character(character);
            } else if (is_white_space(character)) {
                while (true) {
                    character = parser.read_required_character();
                    if (character == '\n' || character == '\t' || character == '\r' || character == ' ') {
                        continue;
                    }
                    break;
                }
                if (character != '=') {
                    parser.throw_unexpected_character(character);
                }
                after_name = true;
                in_name = false;
            } else if (character == '=') {
                after_name = true;
                in_name = false;
            } else {
                parser.throw_unexpected_character(character);
            }
        } else if (after_name) {
            if (character > '\'') {
                parser.throw_unexpected_character(character);
            }
            if (is_white_space(character)) {
                parser.parse_white_space(false);
            } else {
                if (character == '"') {
                    single_quoted = false;
                } else if (character == '\'') {
                    single_quoted = true;
                } else {
                    parser.throw_unexpected_character(character);
                }
                value->characters.clear();
                in_value = true;
                after_name = false;
            }
        } else if (in_value) {
            if (character == '\'' && single_quoted) {
                add_attribute();
                in_value = false;
            } else if (character == '"' && !single_quoted) {
                add_attribute();
                in_value = false;
            } else {
                UnicodeCharacter{.value = character}.append_xml_character(value->characters);
            }
        } else {
            if (character < '?' && is_white_space(character)) {
                parser.parse_white_space(false);
            } else if (character == '/' || character == '>') {
                parser.unread_character();
                parser.pop_function_name();
                parser.return_buffer(std::move(value));
                parser.return_buffer(std::move(name));
                return;
            } else if (is_name_start(character)) {
                name->characters.clear();
                UnicodeCharacter{.value = character}.append_xml_character(name->characters);
                in_name = true;
            } else {
                if (character != '<' || !allow_comments_in_tags) {
                    parser.throw_unexpected_character(character);
                }
                character = parser.read_required_character();
                if (character != '!') {
                    parser.throw_unexpected_character(character);
                }
                character = parser.read_required_character();
                if (character != '-') {
                    parser.throw_unexpected_character(character);
                }
                character = parser.read_required_character();
                if (character != '-') {
                    parser.throw_unexpected_character(character);
                }
                parser.parse_comment();
            }
        }
        character = parser.read_required_character();
        if (parser.end_of_file) {
            parser.throw_unexpected_end_of_file();
        }
    }
}

void XMLDocument::parse_element(XMLParser& parser, XMLTagElement* parent) {
    parser.push_function_name("parseElement");
    auto const first = parser.read_required_character();
    if (first == '!') {
        parser.parse_markup_declaration(parent);
        parser.pop_function_name();
        return;
    }
    if (!is_name_start(first)) {
        parser.throw_unexpected_character(first);
    }
    auto buffer = parser.take_buffer();
    auto const line = parser.line;
    parser.read_name(*buffer, first);
    auto element = XMLTagElement::create(std::string(buffer->characters.begin(), buffer->characters.end()), line);
    buffer->characters.clear();
    parser.parse_white_space(false);
    parse_attributes(parser, element.get());
    auto character = parser.read_character();
    if (character == 0 || parser.end_of_file) {
        parser.throw_error("incomplete file");
    }
    if (character == '/') {
        character = parser.read_character();
        if (character == 0 || parser.end_of_file) {
            parser.throw_error("incomplete file");
        }
        if (character != '>') {
            parser.throw_unexpected_character(character);
        }
    } else if (character == '>') {
        auto has_entity = false;
        while (true) {
            character = parser.read_required_character();
            if (character == '\r') {
                continue;
            }
            if (character == '&') {
                has_entity = true;
            }
            if (character != '<') {
                UnicodeCharacter{.value = character}.append_xml_character(buffer->characters);
                continue;
            }
            flush_text(*element, *buffer, has_entity);
            character = parser.read_required_character();
            if (character == '/') {
                parser.read_end_tag(*element, *buffer);
                break;
            }
            parser.unread_character();
            parse_element(parser, element.get());
        }
    } else {
        parser.throw_unexpected_character(character);
    }
    if (parent != nullptr) {
        parent->add_child(std::move(element));
    } else {
        if (root != nullptr) {
            parser.throw_error("too many roots");
        }
        root = std::move(element);
    }
    parser.return_buffer(std::move(buffer));
    parser.pop_function_name();
}

ErrorObjectReference XMLDocument::load(File* file) {
    ErrorObjectReference result;
    System::take_last_error();
    if (file == nullptr || !file->open_for_reading()) {
        std::string message = System::take_last_error();
        if (message.empty()) {
            message.assign("Cannot open XML-File");
        }
        auto* error = new_xml_error(file->path());
        error->set_message_string(message);
        result = ErrorObjectReference(error);
        return result;
    }
    reset_document();
    try {
        parse(file);
    } catch (std::exception const& exception) {
        std::string message = "Cannot read XML-File";
        auto const* text = exception.what();
        if (text != nullptr && *text != 0) {
            message.append(": ");
            message.append(text);
        }
        auto* error = new_xml_error(file->path());
        error->set_message_string(message);
        result = ErrorObjectReference(error);
        reset_document();
    }
    file->close();
    return result;
}

ErrorObjectReference XMLDocument::load_path(FilePath const& path) {
    auto file = open_file(path);
    if (file == nullptr || !file->exists()) {
        auto* error = new_xml_error(path);
        error->set_message("file not found");
        return ErrorObjectReference(error);
    }
    return load(file.get());
}

ErrorObjectReference XMLDocument::load_with_fallback(JobState& job_state, FilePath const& path, bool& not_found,
                                                     FilePath const* fallback_path) {
    ErrorObjectReference result;
    not_found = false;
    if (File::path_exists(path)) {
        result = load_path(path);
        if (fallback_path == nullptr || result == nullptr || !File::path_exists(*fallback_path)) {
            return result;
        }
        reset_document();
        auto fallback_result = load_path(*fallback_path);
        if (fallback_result != nullptr) {
            return result;
        }
        result.reset();
        File::remove_file(path);
        copy_file(job_state, *fallback_path, path);
        return result;
    }
    if (fallback_path != nullptr && File::path_exists(*fallback_path)) {
        result = load_path(*fallback_path);
        if (result == nullptr) {
            copy_file(job_state, *fallback_path, path);
        }
        return result;
    }
    not_found = true;
    auto* error = new_xml_error(path);
    error->set_message("file not found");
    result = ErrorObjectReference(error);
    return result;
}

void XMLDocument::append_entity(std::vector<std::uint32_t>& characters, char const* entity) {
    for (auto const* character = entity; *character != 0; ++character) {
        characters.push_back(static_cast<std::uint32_t>(*character));
    }
}

void XMLDocument::escape_xml_text(char const* text, std::vector<std::uint32_t>& characters) {
    characters.clear();
    Utf8Decoder decoder{.cursor = text, .invalid = false};
    while (true) {
        auto const character = decoder.next();
        switch (character) {
        case '"':
            append_entity(characters, "&quot;");
            break;
        case '&':
            append_entity(characters, "&amp;");
            break;
        case '\'':
            append_entity(characters, "&apos;");
            break;
        case '<':
            append_entity(characters, "&lt;");
            break;
        case '>':
            append_entity(characters, "&gt;");
            break;
        case 0:
            return;
        default:
            characters.push_back(character);
            break;
        }
    }
}

void XMLDocument::write_xml_characters(bool utf8, File* file, std::uint32_t const* characters, std::size_t count) {
    std::vector<char> bytes;
    bytes.reserve(count * 2);
    if (utf8) {
        Utf8Encoding encoding{};
        for (std::size_t index = 0; index < count; ++index) {
            auto const character = characters[index];
            if (character == 0) {
                break;
            }
            auto const length = encoding.encode_code_point(character);
            for (std::int32_t byte = 0; byte < length; ++byte) {
                bytes.push_back(static_cast<char>(encoding.bytes[static_cast<std::size_t>(byte)]));
            }
        }
    } else {
        for (std::size_t index = 0; index < count; ++index) {
            if (characters[index] == 0) {
                bytes.push_back(0);
            }
        }
    }
    if (!bytes.empty()) {
        file->write(bytes.data(), bytes.size(), 1);
    }
}

void XMLDocument::write_xml_text(bool utf8, File* file, char const* text) {
    if (utf8) {
        file->write_text(text, false);
        return;
    }
    std::vector<std::uint32_t> characters;
    std::string converted;
    utf8_to_unicode(text, characters);
    unicode_to_latin1(characters, converted, false);
    file->write_text(converted.c_str(), false);
}

void XMLDocument::write_element(XMLElement const* element, File* file) const {
    std::vector<std::uint32_t> escaped;
    auto const utf8 = !latin1;
    if (auto const* tag = element->as_tag_element()) {
        auto const has_children = !tag->children.empty();
        auto const has_attributes = !tag->attributes.empty();
        file->write_text("<", false);
        write_xml_text(utf8, file, tag->name.c_str());
        if (has_attributes) {
            auto const count = tag->attributes.size();
            for (std::size_t index = 0; index < count; ++index) {
                file->write_text(" ", false);
                auto const* attribute = tag->attribute(index);
                write_xml_text(utf8, file, attribute->name.c_str());
                file->write_text("=\"", false);
                escape_xml_text(attribute->value.c_str(), escaped);
                write_xml_characters(utf8, file, escaped.data(), escaped.size());
                file->write_text("\"", false);
            }
        }
        if (!has_children) {
            file->write_text("/>", false);
            return;
        }
        file->write_text(">", false);
        for (auto const& child : tag->children) {
            if (child == nullptr) {
                break;
            }
            write_element(child.get(), file);
        }
        file->write_text("</", false);
        write_xml_text(utf8, file, tag->name.c_str());
        file->write_text(">", false);
        return;
    }
    if (auto const* text = element->as_text_element()) {
        escape_xml_text(text->text.c_str(), escaped);
        write_xml_characters(utf8, file, escaped.data(), escaped.size());
        return;
    }
    if (auto const* cdata = element->as_cdata_element()) {
        file->write_text("<![CDATA[", false);
        write_xml_text(utf8, file, cdata->text.c_str());
        file->write_text("]]>", false);
    }
}

ErrorObjectReference XMLDocument::save(File* file) const {
    ErrorObjectReference result;
    if (file == nullptr) {
        FilePath const empty_path{};
        auto* error = new_xml_error(empty_path);
        error->set_message("Cannot save XML-File: Invalid path");
        result = ErrorObjectReference(error);
        return result;
    }
    auto const already_opened = file->is_opened_for_writing();
    System::take_last_error();
    if (!already_opened && !file->open_for_writing()) {
        std::string message = System::take_last_error();
        if (message.empty()) {
            message.assign("Cannot open XML-File for writing");
        }
        auto* error = new_xml_error(file->path());
        error->set_message_string(message);
        result = ErrorObjectReference(error);
        return result;
    }
    file->write_text("<?xml version=\"1.0\" encoding=\"", false);
    file->write_text(!latin1 ? "UTF-8\"" : "ISO-8859-1\"", false);
    file->write_text("?>\n", false);
    write_element(root.get(), file);
    if (file->has_error()) {
        auto* error = new_xml_error(file->path());
        error->set_message("Cannot write XML-File");
        result = ErrorObjectReference(error);
    }
    if (!already_opened) {
        file->close();
    }
    return result;
}

bool XMLDocument::save_with_backup(JobState& job_state, FilePath const& path, FilePath const* previous_path) const {
    if (previous_path != nullptr && File::path_exists(path)) {
        if (File::path_exists(*previous_path)) {
            File::remove_file(*previous_path);
        }
        copy_file(job_state, path, *previous_path);
    }
    auto file = open_normal_file(path);
    if (file == nullptr) {
        std::string text;
        path.get_text(text);
        job_state.add_error_formatted("Cannot create file %s", text.c_str());
        return false;
    }
    auto error = save(file.get());
    auto const saved = error == nullptr;
    if (!saved) {
        job_state.add_error_object("Cannot save XML file", error);
        return false;
    }
    if (previous_path != nullptr) {
        static_cast<void>(File::path_exists(*previous_path));
    }
    return true;
}
}
