#pragma once

#include "engine/error_object.hpp"
#include "engine/html_element.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct HTMLTagElement : HTMLElement {
    bool is_text() const override;
    bool has_name(char const* candidate) const override;
    void dump(std::int32_t depth) override;

    std::vector<HTMLAttribute> attributes;
    std::vector<std::unique_ptr<HTMLElement>> children;

    void add_child(std::unique_ptr<HTMLElement> child);
    void add_text(char const* text);
    bool get_attribute(char const* name, std::string& value) const;
    bool get_integer_attribute(char const* name, std::int32_t* value) const;
    bool get_color_attribute(char const* name, std::uint32_t* color) const;
    bool get_dimension_attribute(char const* name, bool* has_absolute, std::int32_t* absolute, bool* has_percent,
                                 std::int32_t* percent) const;
    HTMLAttribute const* find_attribute(char const* name) const;

private:
    static bool is_digit(char character);
    static std::int32_t hex_digit(char character);
    static bool hex_byte(char high, char low, std::uint32_t& byte);
};
}
