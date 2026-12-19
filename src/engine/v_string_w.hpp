#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
struct VStringW {
    virtual ~VStringW() = default;
    virtual std::size_t size() const = 0;
    virtual wchar_t* c_str() const = 0;
    virtual void reserve(std::size_t requested) = 0;
    virtual void erase(std::size_t position, std::size_t count) = 0;
    virtual void resize(std::size_t new_length) = 0;
    virtual void set_character(std::size_t index, wchar_t character) = 0;
    virtual void insert_character(std::size_t position, wchar_t character);
    virtual void insert(std::size_t position, wchar_t const* text);
    virtual VStringW& assign(wchar_t const* text) = 0;
    virtual VStringW& assign_utf8(char const* text);
    virtual VStringW& append_character(wchar_t character);
    virtual VStringW& append(wchar_t const* text) = 0;

    wchar_t* characters = nullptr;
    std::size_t capacity = 0;
    std::size_t length = 0;

    void append_character_unless(wchar_t character, bool skip);
    bool equals(wchar_t const* text) const;
    bool ends_with_type_marker() const;
    bool is_less_than(VStringW const& other) const;
    void remove_null_characters();
    void trim();
    void convert_to_lower_case();
    std::size_t find_character(std::int32_t character, std::size_t start) const;
    void assign_float_text(float value);
    void assign_double_text(double value);
    void assign_utf8_string(std::string const& text);
    void get_utf8_text(std::string& text) const;
    std::string utf8_text() const;
    void format(char const* format_text, ...);
    void to_ascii(std::string& ascii) const;
    void complete_general_text();
    void assign_long_text(std::int64_t value);

protected:
    void append_utf8_as_utf16(char const* text);
};
}
