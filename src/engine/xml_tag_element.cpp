#include "engine/xml.hpp"

#include "engine/allege.hpp"
#include "engine/collada/number_list.hpp"
#include "engine/color.hpp"
#include "engine/locale_scope.hpp"
#include "engine/string_tools.hpp"
#include "engine/text_format.hpp"
#include "engine/xml_element.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "engine/xml_text_element.hpp"
#include "engine/xmlc_data_element.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine {
namespace {
std::unique_ptr<XMLElement> const* children_end(std::vector<std::unique_ptr<XMLElement>> const& children) {
    return children.data() + children.size();
}

XMLTextElement const* first_text_element(std::vector<std::unique_ptr<XMLElement>> const& children) {
    for (auto const& child : children) {
        auto const* text = child->as_text_element();
        if (text != nullptr) {
            return text;
        }
    }
    return nullptr;
}

bool parse_unsigned_text(std::string const& text, std::uint32_t& value) {
    std::uint64_t const parsed = std::strtoull(text.c_str(), nullptr, 10);
    value = parsed < 0xffffffff ? static_cast<std::uint32_t>(parsed) : 0xffffffff;
    return true;
}
}

std::unique_ptr<XMLTagElement> XMLTagElement::create(std::string&& name, std::int32_t line) {
    return std::make_unique<XMLTagElement>(std::move(name), line);
}

std::unique_ptr<XMLTagElement> XMLTagElement::create_named(char const* name) {
    return create(std::string(name), -1);
}

XMLTagElement* XMLTagElement::as_tag_element() const {
    return const_cast<XMLTagElement*>(this);
}

void XMLTagElement::add_child(std::unique_ptr<XMLElement> child) {
    children.push_back(std::move(child));
}

XMLTagElement* XMLTagElement::add_tag_element(char const* name) {
    auto tag = create_named(name);
    auto* const added = tag.get();
    add_child(std::move(tag));
    return added;
}

XMLTagElement* XMLTagElement::add_tag_element_taking_name(std::string& name) {
    auto tag = create(std::move(name), -1);
    auto* const added = tag.get();
    add_child(std::move(tag));
    return added;
}

void XMLTagElement::add_text(std::string const& text) {
    add_child(XMLTextElement::create_copied(text));
}

void XMLTagElement::add_text_characters(char const* text) {
    std::string copied(text);
    add_child(XMLTextElement::create_moved(copied));
}

void XMLTagElement::add_text_taking_string(std::string& text) {
    add_child(XMLTextElement::create_moved(text));
}

void XMLTagElement::add_text_range(char const* characters, std::size_t count) {
    add_child(std::make_unique<XMLTextElement>(characters, count));
}

void XMLTagElement::add_cdata(std::string const& text) {
    add_child(XMLCDataElement::create_copied(text));
}

void XMLTagElement::add_tag_with_text(char const* name, char const* text) {
    auto tag = create_named(name);
    tag->add_text_characters(text);
    add_child(std::move(tag));
}

void XMLTagElement::add_tag_with_text_string(char const* name, std::string const& text) {
    auto tag = create_named(name);
    tag->add_text(text);
    add_child(std::move(tag));
}

void XMLTagElement::add_tag_with_text_taking_string(char const* name, std::string& text) {
    auto tag = create_named(name);
    tag->add_child(XMLTextElement::create_moved(text));
    add_child(std::move(tag));
}

void XMLTagElement::add_tag_with_bool(char const* name, bool value) {
    add_tag_with_text(name, value ? "true" : "false");
}

void XMLTagElement::add_tag_with_int32(char const* name, std::int32_t value) {
    auto tag = create_named(name);
    std::string text;
    format_text(text, "%d", value);
    tag->add_child(XMLTextElement::create_moved(text));
    add_child(std::move(tag));
}

void XMLTagElement::add_tag_with_double(char const* name, double value) {
    auto tag = create_named(name);
    ClassicLocaleScope const scope;
    std::string text;
    format_text(text, "%g", value);
    tag->add_child(XMLTextElement::create_moved(text));
    add_child(std::move(tag));
}

void XMLTagElement::add_attribute(char const* name, std::string const& value) {
    attributes.push_back({.name = name, .value = value});
}

void XMLTagElement::add_attribute_text(char const* name, char const* value) {
    attributes.push_back({.name = name, .value = value});
}

void XMLTagElement::add_attribute_taking_value(char const* name, std::string& value) {
    attributes.push_back({.name = name, .value = std::move(value)});
}

void XMLTagElement::add_bool_attribute(char const* name, bool value) {
    add_attribute_text(name, value ? "true" : "false");
}

void XMLTagElement::add_int32_attribute(char const* name, std::int32_t value) {
    std::string text;
    format_text(text, "%d", value);
    add_attribute_taking_value(name, text);
}

void XMLTagElement::add_uint32_attribute(char const* name, std::uint32_t value) {
    std::string text;
    format_text(text, "%u", value);
    add_attribute_taking_value(name, text);
}

void XMLTagElement::add_double_attribute(char const* name, double value) {
    std::string text;
    ClassicLocaleScope const scope;
    format_text(text, "%g", value);
    add_attribute_taking_value(name, text);
}

XMLAttribute const* XMLTagElement::find_attribute(char const* name) const {
    for (auto const& attribute : attributes) {
        if (attribute.name == name) {
            return &attribute;
        }
    }
    return nullptr;
}

XMLAttribute const* XMLTagElement::attribute(std::size_t index) const {
    ASSERT_VECTOR_INDEX(index, attributes.size());
    return &attributes[index];
}

std::size_t XMLTagElement::attribute_count() const {
    return attributes.size();
}

bool XMLTagElement::get_attribute(char const* name, std::string& value) const {
    auto const* found = find_attribute(name);
    if (found == nullptr) {
        return false;
    }
    value = found->value;
    return true;
}

bool XMLTagElement::get_bool_attribute(char const* name, bool& value) const {
    auto const* found = find_attribute(name);
    if (found == nullptr) {
        return false;
    }
    if (compare_case_insensitive_utf8(found->value.c_str(), "true") == 0) {
        value = true;
        return true;
    }
    if (compare_case_insensitive_utf8(found->value.c_str(), "false") != 0) {
        return false;
    }
    value = false;
    return true;
}

bool XMLTagElement::get_int32_attribute(char const* name, std::int32_t& value) const {
    auto const* found = find_attribute(name);
    if (found == nullptr) {
        return false;
    }
    value = to_int32(found->value.c_str());
    return true;
}

bool XMLTagElement::get_uint32_attribute(char const* name, std::uint32_t& value) const {
    auto const* found = find_attribute(name);
    if (found == nullptr) {
        return false;
    }
    return parse_unsigned_text(found->value, value);
}

bool XMLTagElement::get_double_attribute(char const* name, double& value) const {
    auto const* found = find_attribute(name);
    if (found == nullptr) {
        return false;
    }
    ClassicLocaleScope const scope;
    value = to_double(found->value.c_str(), nullptr);
    return true;
}

bool XMLTagElement::get_float_attribute(char const* name, float& value) const {
    auto number = 0.0;
    if (!get_double_attribute(name, number)) {
        return false;
    }
    value = static_cast<float>(number);
    return true;
}

bool XMLTagElement::has_name(char const* candidate) const {
    return string_equals(name, candidate);
}

XMLTagIterator XMLTagElement::tag_elements() const {
    return {.position = children.data(), .end = children.data() + children.size(), .name = nullptr};
}

XMLTagIterator XMLTagElement::tag_elements(char const* name) const {
    auto const* end = children_end(children);
    for (auto const* position = children.data(); position != end; ++position) {
        auto const* tag = (*position)->as_tag_element();
        if (tag != nullptr && tag->name == name) {
            return {.position = position, .end = children_end(children), .name = &tag->name};
        }
    }
    end = children_end(children);
    return {.position = end, .end = end, .name = nullptr};
}

XMLTagElement* XMLTagElement::find_tag_element(char const* name) const {
    auto iterator = tag_elements(name);
    return iterator.next();
}

XMLTagElement* XMLTagElement::find_tag_element_of_name(char const* name) const {
    auto iterator = tag_elements(name);
    return iterator.next();
}

bool XMLTagElement::has_tag_element(char const* name) const {
    for (auto const& child : children) {
        auto const* tag = child->as_tag_element();
        if (tag != nullptr && tag->name == name) {
            return true;
        }
    }
    return false;
}

std::string const* XMLTagElement::text() const {
    auto const* text = first_text_element(children);
    if (text == nullptr) {
        return nullptr;
    }
    return &text->text;
}

bool XMLTagElement::get_text(std::string& text) const {
    auto const* found = first_text_element(children);
    if (found != nullptr) {
        text = found->text;
        return true;
    }
    text.clear();
    return false;
}

char const* XMLTagElement::cdata() const {
    for (auto const& child : children) {
        auto const* cdata = child->as_cdata_element();
        if (cdata != nullptr) {
            return cdata->text.c_str();
        }
    }
    return nullptr;
}

bool XMLTagElement::get_double_text(double& value) const {
    auto const* found = first_text_element(children);
    if (found == nullptr || found->text.empty()) {
        return false;
    }
    ClassicLocaleScope const scope;
    value = to_double(found->text.c_str(), nullptr);
    return true;
}

bool XMLTagElement::get_tag_text(char const* name, std::string& text) const {
    auto const* tag = find_tag_element(name);
    if (tag == nullptr) {
        return false;
    }
    auto const* found = first_text_element(tag->children);
    if (found != nullptr) {
        text = found->text;
        return true;
    }
    text.clear();
    return true;
}

bool XMLTagElement::get_tag_bool(char const* name, bool& value) const {
    auto const* tag = find_tag_element(name);
    if (tag == nullptr) {
        return false;
    }
    auto const* found = first_text_element(tag->children);
    if (found == nullptr || found->text.empty()) {
        return false;
    }
    if (compare_case_insensitive(found->text.c_str(), "true") == 0) {
        value = true;
        return true;
    }
    if (compare_case_insensitive(found->text.c_str(), "false") != 0) {
        return false;
    }
    value = false;
    return true;
}

bool XMLTagElement::get_tag_int32(char const* name, std::int32_t& value) const {
    auto const* tag = find_tag_element(name);
    if (tag == nullptr) {
        return false;
    }
    auto const* found = first_text_element(tag->children);
    if (found == nullptr || found->text.empty()) {
        return false;
    }
    value = to_int32(found->text.c_str());
    return true;
}

bool XMLTagElement::get_tag_uint32(char const* name, std::uint32_t& value) const {
    auto const* tag = find_tag_element(name);
    if (tag == nullptr) {
        return false;
    }
    auto const* found = first_text_element(tag->children);
    if (found == nullptr || found->text.empty()) {
        return false;
    }
    return parse_unsigned_text(found->text, value);
}

bool XMLTagElement::get_tag_double(char const* name, double& value) const {
    auto const* tag = find_tag_element(name);
    if (tag == nullptr) {
        return false;
    }
    auto const* found = first_text_element(tag->children);
    if (found == nullptr || found->text.empty()) {
        return false;
    }
    ClassicLocaleScope const scope;
    value = to_double(found->text.c_str(), nullptr);
    return true;
}

bool XMLTagElement::get_tag_vector3(char const* name, Vector3<float>& value) const {
    auto const* tag = find_tag_element(name);
    if (tag == nullptr) {
        return false;
    }
    auto const* tag_text = tag->text();
    if (tag_text == nullptr) {
        return false;
    }
    std::vector<char> buffer;
    std::array<double, 3> values;
    if (!collada::parse_doubles(tag_text->c_str(), values.size(), buffer, values.data())) {
        return false;
    }
    value.x = static_cast<float>(values[0]);
    value.y = static_cast<float>(values[1]);
    value.z = static_cast<float>(values[2]);
    return true;
}

bool XMLTagElement::get_color(std::uint32_t& color) const {
    double red;
    double green;
    double blue;
    double alpha;
    if (!get_double_attribute("r", red)) {
        return false;
    }
    if (!get_double_attribute("g", green)) {
        return false;
    }
    if (!get_double_attribute("b", blue)) {
        return false;
    }
    auto const red_fraction = static_cast<float>(red);
    auto const green_fraction = static_cast<float>(green);
    auto const blue_fraction = static_cast<float>(blue);
    auto const alpha_fraction = get_double_attribute("a", alpha) ? static_cast<float>(alpha) : 1.0f;
    PackedColor packed{color};
    packed.set_red_fraction(red_fraction);
    packed.set_green_fraction(green_fraction);
    packed.set_blue_fraction(blue_fraction);
    packed.set_alpha_fraction(alpha_fraction);
    color = packed.channels;
    return true;
}

bool XMLTagElement::get_tag_color(char const* name, std::uint32_t& color) const {
    auto const* tag = find_tag_element(name);
    if (tag == nullptr) {
        return false;
    }
    return tag->get_color(color);
}

XMLTagElement* XMLTagElement::add_color_tag(char const* name, bool with_alpha, std::uint32_t color) {
    auto* tag = add_tag_element(name);
    auto const red = static_cast<float>(color & 0xff) / 255.0f;
    auto const green = static_cast<float>((color >> 8) & 0xff) / 255.0f;
    auto const blue = static_cast<float>((color >> 16) & 0xff) / 255.0f;
    tag->add_double_attribute("r", red);
    tag->add_double_attribute("g", green);
    tag->add_double_attribute("b", blue);
    if (with_alpha) {
        tag->add_double_attribute("a", static_cast<float>((color >> 24) & 0xff) / 255.0f);
    }
    return tag;
}

void XMLTagElement::add_tag_vector3(char const* name, Vector3<float> const& value) {
    ClassicLocaleScope const locale;
    std::string formatted;
    format_text(formatted, "%g %g %g", static_cast<double>(value.x), static_cast<double>(value.y), static_cast<double>(value.z));
    add_tag_with_text_string(name, formatted);
}

void XMLTagElement::add_vector3_attributes(Vector3<float> const& value) {
    add_double_attribute("x", value.x);
    add_double_attribute("y", value.y);
    add_double_attribute("z", value.z);
}

void XMLTagElement::add_relative_path_tag(char const* name, FilePath const& base_directory, FilePath const& path, FilePath& relative_path) {
    base_directory.relative_path_via_original(path, relative_path);
    add_tag_with_text_string(name, relative_path.text);
}

void XMLTagElement::format(char const* indentation, std::int32_t depth) {
    auto const count = children.size();
    if (count == 0) {
        return;
    }
    for (auto const& child : children) {
        if (child->as_tag_element() == nullptr) {
            return;
        }
    }
    for (std::size_t index = 0; index < count; ++index) {
        static_cast<XMLTagElement*>(children[index].get())->format(indentation, depth + 1);
    }
    std::string separator;
    separator.reserve(std::strlen(indentation) * static_cast<std::size_t>(static_cast<std::int64_t>(depth + 1)) + 1);
    separator.assign("\n");
    if (depth >= 0) {
        for (auto repeat = depth + 1; repeat != 0; --repeat) {
            separator.append(indentation);
        }
    }
    for (auto index = count - 1; index != static_cast<std::size_t>(-1); --index) {
        auto text = XMLTextElement::create_copied(separator);
        ASSERT(children.size() >= index);
        if (index == children.size()) {
            children.push_back(std::move(text));
            continue;
        }
        children.insert(children.begin() + static_cast<std::ptrdiff_t>(index), std::move(text));
    }
    if (depth >= 0) {
        separator.resize(separator.size() - std::strlen(indentation), 0);
    }
    add_text(separator);
}
}
