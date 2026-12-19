#pragma once

#include "engine/error_object.hpp"
#include "engine/file_path.hpp"
#include "engine/unicode.hpp"
#include "engine/vector.hpp"
#include "engine/xml_element.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine {
struct File;
struct JobState;
struct XMLParser;
struct XMLTagElement;
struct XMLTextElement;
struct XMLCDataElement;

struct XMLAttribute {
    std::string name;
    std::string value;
};

struct XMLTagIterator;

struct XMLTagElement : XMLElement {
    XMLTagElement(std::string&& name, std::int32_t line) : name(std::move(name)), line(line) {
    }

    std::string name;
    std::vector<XMLAttribute> attributes;
    std::vector<std::unique_ptr<XMLElement>> children;
    std::int32_t line = -1;

    static std::unique_ptr<XMLTagElement> create(std::string&& name, std::int32_t line);
    static std::unique_ptr<XMLTagElement> create_named(char const* name);

    void print(std::size_t depth) const override;
    XMLTagElement* as_tag_element() const override;

    void add_child(std::unique_ptr<XMLElement> child);
    XMLTagElement* add_tag_element(char const* name);
    XMLTagElement* add_tag_element_taking_name(std::string& name);
    void add_text(std::string const& text);
    void add_text_characters(char const* text);
    void add_text_taking_string(std::string& text);
    void add_text_range(char const* characters, std::size_t count);
    void add_cdata(std::string const& text);
    void add_tag_with_text(char const* name, char const* text);
    void add_tag_with_text_string(char const* name, std::string const& text);
    void add_tag_with_text_taking_string(char const* name, std::string& text);
    void add_tag_with_bool(char const* name, bool value);
    void add_tag_with_int32(char const* name, std::int32_t value);
    void add_tag_with_double(char const* name, double value);
    void add_tag_vector3(char const* name, Vector3<float> const& value);
    void add_vector3_attributes(Vector3<float> const& value);
    XMLTagElement* add_color_tag(char const* name, bool with_alpha, std::uint32_t color);
    void add_relative_path_tag(char const* name, FilePath const& base_directory, FilePath const& path, FilePath& relative_path);

    void add_attribute(char const* name, std::string const& value);
    void add_attribute_text(char const* name, char const* value);
    void add_attribute_taking_value(char const* name, std::string& value);
    void add_bool_attribute(char const* name, bool value);
    void add_int32_attribute(char const* name, std::int32_t value);
    void add_uint32_attribute(char const* name, std::uint32_t value);
    void add_double_attribute(char const* name, double value);

    XMLAttribute const* find_attribute(char const* name) const;
    XMLAttribute const* attribute(std::size_t index) const;
    std::size_t attribute_count() const;
    bool get_attribute(char const* name, std::string& value) const;
    bool get_bool_attribute(char const* name, bool& value) const;
    bool get_int32_attribute(char const* name, std::int32_t& value) const;
    bool get_uint32_attribute(char const* name, std::uint32_t& value) const;
    bool get_double_attribute(char const* name, double& value) const;
    bool get_float_attribute(char const* name, float& value) const;
    bool has_name(char const* candidate) const;

    XMLTagIterator tag_elements() const;
    XMLTagIterator tag_elements(char const* name) const;
    XMLTagElement* find_tag_element(char const* name) const;
    XMLTagElement* find_tag_element_of_name(char const* name) const;
    bool has_tag_element(char const* name) const;
    std::string const* text() const;
    bool get_text(std::string& text) const;
    char const* cdata() const;
    bool get_double_text(double& value) const;
    bool get_tag_text(char const* name, std::string& text) const;
    bool get_tag_bool(char const* name, bool& value) const;
    bool get_tag_int32(char const* name, std::int32_t& value) const;
    bool get_tag_uint32(char const* name, std::uint32_t& value) const;
    bool get_tag_double(char const* name, double& value) const;
    bool get_tag_vector3(char const* name, Vector3<float>& value) const;
    bool get_color(std::uint32_t& color) const;
    bool get_tag_color(char const* name, std::uint32_t& color) const;

    void format(char const* indentation, std::int32_t depth);
};

struct XMLParserBuffer;

struct XMLDocument {
    std::unique_ptr<XMLTagElement> root;
    bool latin1 = false;
    bool standalone = false;
    bool allow_comments_in_tags = false;

    XMLTagElement* create_root(char const* name);
    void format(char const* indentation);

    void parse(File* file);
    void parse_declaration(XMLParser& parser);
    void parse_element(XMLParser& parser, XMLTagElement* parent);
    void parse_attributes(XMLParser& parser, XMLTagElement* element) const;
    ErrorObjectReference load(File* file);
    ErrorObjectReference load_path(FilePath const& path);
    ErrorObjectReference load_with_fallback(JobState& job_state, FilePath const& path, bool& not_found, FilePath const* fallback_path);
    ErrorObjectReference save(File* file) const;
    bool save_with_backup(JobState& job_state, FilePath const& path, FilePath const* previous_path) const;
    void write_element(XMLElement const* element, File* file) const;
    void reset_document();

private:
    static void push_decoded(std::string& text, std::uint32_t value);
    static void decode_numeric_entity(std::string& text, char const* entity, std::size_t length);
    static void decode_hexadecimal_entity(std::string& text, char const* entity, std::size_t length);
    static void decode_hash_entity(std::string& text, char const* entity, std::size_t length);
    static void decode_entity(std::string& text, char const* entity, std::size_t length);
    static std::string decode_entities(std::vector<char> const& characters);
    static void flush_text(XMLTagElement& element, XMLParserBuffer& buffer, bool& has_entity);
    static void append_entity(std::vector<std::uint32_t>& characters, char const* entity);
    static void escape_xml_text(char const* text, std::vector<std::uint32_t>& characters);
    static void write_xml_characters(bool utf8, File* file, std::uint32_t const* characters, std::size_t count);
    static void write_xml_text(bool utf8, File* file, char const* text);
};

struct XMLDocumentScope {
    XMLDocument document;

    XMLDocumentScope() = default;
    XMLDocumentScope(XMLDocumentScope const&) = delete;
    XMLDocumentScope& operator=(XMLDocumentScope const&) = delete;
};

struct XMLParserFunctionName {
    char const* name = nullptr;
};

struct XMLParserBuffer {
    std::vector<char> characters;
};

void copy_file(JobState& job_state, FilePath const& from, FilePath const& to);

}
