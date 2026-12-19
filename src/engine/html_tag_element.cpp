#include "engine/html_tag_element.hpp"

#include "engine/html_element.hpp"
#include "engine/html_text_element.hpp"
#include "engine/log_function.hpp"
#include "engine/string_tools.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <utility>

namespace engine {
namespace {
struct NamedColor {
    char const* name;
    std::uint32_t color;
};

constexpr std::array NAMED_COLORS = {
    NamedColor{.name = "black", .color = 0xff000000},   NamedColor{.name = "maroon", .color = 0xff000080},
    NamedColor{.name = "green", .color = 0xff008000},   NamedColor{.name = "olive", .color = 0xff008080},
    NamedColor{.name = "navy", .color = 0xff800000},    NamedColor{.name = "purple", .color = 0xff800080},
    NamedColor{.name = "teal", .color = 0xff808000},    NamedColor{.name = "silver", .color = 0xffc0c0c0},
    NamedColor{.name = "gray", .color = 0xff808080},    NamedColor{.name = "red", .color = 0xff0000ff},
    NamedColor{.name = "lime", .color = 0xff00ff00},    NamedColor{.name = "yellow", .color = 0xff00ffff},
    NamedColor{.name = "blue", .color = 0xffff0000},    NamedColor{.name = "fuchsia", .color = 0xffff00ff},
    NamedColor{.name = "aqua", .color = 0xffffff00},    NamedColor{.name = "white", .color = 0xffffffff},
};

constexpr std::int32_t HEX_DIGIT_INVALID = -1;
}

bool HTMLTagElement::is_digit(char character) {
    return static_cast<std::uint32_t>(static_cast<std::uint8_t>(character)) - '0' < 10;
}

std::int32_t HTMLTagElement::hex_digit(char character) {
    auto const value = static_cast<std::uint32_t>(static_cast<std::uint8_t>(character));
    if (value - '0' < 10) {
        return static_cast<std::int32_t>(value - '0');
    }
    if (value - 'a' < 6) {
        return static_cast<std::int32_t>(value - 'a' + 10);
    }
    if (value - 'A' < 6) {
        return static_cast<std::int32_t>(value - 'A' + 10);
    }
    return HEX_DIGIT_INVALID;
}

bool HTMLTagElement::hex_byte(char high, char low, std::uint32_t& byte) {
    auto const high_value = hex_digit(high);
    auto const low_value = hex_digit(low);
    if (high_value == HEX_DIGIT_INVALID || low_value == HEX_DIGIT_INVALID) {
        return false;
    }
    byte = static_cast<std::uint32_t>(high_value * 16 + low_value);
    return true;
}

HTMLAttribute const* HTMLTagElement::find_attribute(char const* name) const {
    for (auto const& attribute : attributes) {
        if (compare_case_insensitive_utf8(attribute.name.c_str(), name) == 0) {
            return &attribute;
        }
    }
    return nullptr;
}

bool HTMLTagElement::is_text() const {
    return false;
}

bool HTMLTagElement::has_name(char const* candidate) const {
    return compare_case_insensitive_utf8(value.c_str(), candidate) == 0;
}

void HTMLTagElement::dump(std::int32_t depth) {
    auto const attribute_count = attributes.size();
    write_indentation(depth);
    log_notice("Name: %s\n", value.c_str());
    write_indentation(depth);
    log_notice("Attributes: %d\n", static_cast<std::int32_t>(attribute_count));
    for (std::size_t index = 0; index < static_cast<std::uint32_t>(attribute_count); ++index) {
        write_indentation(depth);
        log_notice("Attr Name: %s\n", attributes[index].name.c_str());
        write_indentation(depth);
        log_notice("Attr Value: %s\n", attributes[index].value.c_str());
    }
    for (auto const& child : children) {
        child->dump(depth + 1);
    }
}

void HTMLTagElement::add_child(std::unique_ptr<HTMLElement> child) {
    children.push_back(std::move(child));
}

void HTMLTagElement::add_text(char const* text) {
    add_child(std::make_unique<HTMLTextElement>(text));
}

bool HTMLTagElement::get_attribute(char const* name, std::string& value) const {
    auto const* attribute = find_attribute(name);
    if (attribute == nullptr) {
        return false;
    }
    value = attribute->value;
    return true;
}

bool HTMLTagElement::get_integer_attribute(char const* name, std::int32_t* value) const {
    auto const* attribute = find_attribute(name);
    if (attribute == nullptr) {
        return false;
    }
    *value = to_int32(attribute->value.c_str());
    return true;
}

bool HTMLTagElement::get_color_attribute(char const* name, std::uint32_t* color) const {
    auto const* attribute = find_attribute(name);
    if (attribute == nullptr) {
        return false;
    }
    auto const* const text = attribute->value.c_str();
    for (auto const& named : NAMED_COLORS) {
        if (compare_case_insensitive_utf8(text, named.name) == 0) {
            *color = named.color;
            return true;
        }
    }
    if (std::strlen(text) != 7 || text[0] != '#') {
        return false;
    }
    std::uint32_t red = 0;
    std::uint32_t green = 0;
    std::uint32_t blue = 0;
    if (!hex_byte(text[1], text[2], red) || !hex_byte(text[3], text[4], green) || !hex_byte(text[5], text[6], blue)) {
        return false;
    }
    *color = 0xff000000 | (blue << 16) | (green << 8) | red;
    return true;
}

bool HTMLTagElement::get_dimension_attribute(char const* name, bool* has_absolute, std::int32_t* absolute, bool* has_percent,
                                             std::int32_t* percent) const {
    *has_absolute = false;
    *absolute = 0;
    *has_percent = false;
    *percent = 0;
    auto const* attribute = find_attribute(name);
    if (attribute == nullptr) {
        return false;
    }
    auto const* text = attribute->value.c_str();
    *percent = 0;
    auto length = std::strlen(text);
    if (length >= 2 && text[length - 1] == '%' && is_digit(text[0])) {
        std::uint32_t number = 0;
        std::size_t index = 0;
        while (true) {
            number = number * 10 + static_cast<std::uint32_t>(text[index]) - '0';
            *percent = static_cast<std::int32_t>(number);
            if (index == length - 2) {
                ++index;
                break;
            }
            auto const next = text[index + 1];
            ++index;
            if (!is_digit(next)) {
                break;
            }
        }
        if (index >= length - 1) {
            *percent = std::min(std::max(*percent, 1), 100);
            *has_percent = true;
            return true;
        }
    }
    *absolute = 0;
    length = std::strlen(text);
    if (length == 0 || !is_digit(text[0])) {
        return false;
    }
    std::uint32_t number = 0;
    std::size_t index = 0;
    while (true) {
        number = number * 10 + static_cast<std::uint32_t>(text[index]) - '0';
        *absolute = static_cast<std::int32_t>(number);
        if (length == index + 1) {
            index = length;
            break;
        }
        ++index;
        if (!is_digit(text[index])) {
            break;
        }
    }
    if (index >= length) {
        *absolute = std::min(std::max(*absolute, 1), 16000);
        *has_absolute = true;
        return true;
    }
    return false;
}
}
